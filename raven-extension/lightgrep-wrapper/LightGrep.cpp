//LightGrep.cpp
#include "pch.h"

#include "LightGrep.h"
#include "RavenUtils.h"

//#define	DEBUGGING_LightGrep

using	ArrCharPtrPtr = std::unique_ptr<const char* []>;

namespace {
	using namespace finder;

	auto	dup{ [](const char* s) -> char* { return s ? std::strcpy(new char[std::strlen(s) + 1], s) : nullptr; } };

	inline ArrCharPtrPtr c_str_arr(const std::vector<std::string>& vec) {
		const size_t	size = vec.size();
		ArrCharPtrPtr	arr(new const char* [size]);

		for (uint32_t i = 0; i < size; ++i) {
			arr[i] = vec[i].c_str();
		}
		return std::move(arr);
	}


	ErrorInfo::Ptr	build_tree(PatternDef const& pd, ParseTree *tree) {
		Pattern		pattern{ pd._pattern, pd._kind == PatternKind::FixedString, pd._case_sensitive == CaseSensitive::No };

		if (parse(pattern, *tree)) {
			if (tree->Root && tree->Root->Child.Left
#ifdef _WIN32
                    && !IsBadReadPtr(tree->Root->Child.Left, sizeof(int))
#endif
               ) 
			{ }
			else
				return ErrorInfo::create("Bad ParseTree '" + pattern.Expression + "' , Encoding " + pattern.Encoding);
		}
		else
			return ErrorInfo::create("Could not parse '" + pattern.Expression + "' , Encoding " + pattern.Encoding);
		
		return ErrorInfo::Ptr();
	}
}

namespace finder {
	LightGrep::LightGrep()
	{ }

	ErrorInfo::Ptr LightGrep::setup(Patterns const& patterns, Automaton automaton) {
		using namespace		boost;
		using namespace		raven_utils_ns;
		ErrorInfo::Ptr		errors;

		try {
			uint32_t		label{ 0 };
			FSMThingy		fsm{ 1 };

			for (auto const& pd : patterns) {
				ParseTree	tree;

				try {
					if (ErrorInfo::Ptr error = build_tree(pd, &tree))
						errors = ErrorInfo::append(errors, error);
					else {
						for (auto const& encoding : pd._encodings) {
							fsm.addPattern(tree, encoding.c_str(), label++);
						}
					}
				}
				catch (std::exception const& ex) {
					errors = ErrorInfo::append(errors, ErrorInfo::create(ex));
				}
			}

			fsm.finalizeGraph(automaton == Automaton::DFA);

			if (!errors)
				_program = Compiler::createProgram(*fsm.Fsm);

#ifdef DEBUGGING_LightGrep
			std::cerr << "\n" << *(_program->Impl) << "\n";
			writeGraphviz(std::cerr, *(_fsm->Impl->Fsm));
#endif //DEBUGGING_LightGrep
		}
		catch (std::exception const& ex) {
			errors = ErrorInfo::append(errors, ErrorInfo::create(ex));
		}

		return errors;
	}

	ErrorInfo::Ptr	 LightGrep::search(MemoryRegion const& region, uint64_t start_offset, void* user_data, LG_HITCALLBACK_FN callback_fn) {
		using namespace		raven_utils_ns;
		ErrorInfo::Ptr		errors;
		byte const		  *	start{ boost::begin(region) };
		byte const		  *	end{ boost::end(region) };

		try {
			if (_program) {
				_vm = VmInterface::create(_program);

#ifdef DEBUGGING_LightGrep
				_vm->setDebugRange(start_offset, std::distance(start, end));
#endif //DEBUGGING_LightGrep

				_vm->search(start, end, start_offset, callback_fn, user_data);
				_vm->closeOut(callback_fn, user_data);
			}
			else
				errors = ErrorInfo::append(errors, ErrorInfo::create("no program"));
		}
		catch (std::exception const& ex) {
			errors = ErrorInfo::append(errors, ErrorInfo::create(ex));
		}

		return errors;
	}

	//https://stackoverflow.com/questions/1000663/using-a-c-class-member-function-as-a-c-callback-function
	template <typename T> struct CallbackT;

	template <typename Ret, typename... Params>
	struct CallbackT<Ret(Params...)> {
		template <typename... Args>
		static Ret callback(Args... args) {
			func(args...);
		}
		static std::function<Ret(Params...)> func;
	};

	template <typename Ret, typename... Params>
	std::function<Ret(Params...)> CallbackT<Ret(Params...)>::func;

	ErrorInfo::Ptr	LightGrep::search(MemoryRegion const& region, uint64_t start_offset, Callback& callback) {
		using		std::placeholders::_1;
		using		std::placeholders::_2;
		using		LG_CB = void(void*, const LG_SearchHit * const);

		struct CallbackAdapter {
			MemoryRegion const& _region;
			ErrorInfo::Ptr		errors;

			void	adapter(void* userData, const LG_SearchHit* const hit) {
								try {
									(*reinterpret_cast<Callback*>(userData))(_region, hit->Start, hit->End, hit->KeywordIndex);
								}
								catch (std::exception const& ex) {
									errors = ErrorInfo::append(errors, ErrorInfo::create(ex));
								}
							}
		}	cb{ region };

		CallbackT<LG_CB>::	func = std::bind(&CallbackAdapter::adapter, &cb, _1, _2);
		LG_HITCALLBACK_FN	func = CallbackT<LG_CB>::callback;
		ErrorInfo::Ptr		errors = search(region, start_offset, static_cast<void*>(&callback), func);

		if (cb.errors)
			errors = ErrorInfo::append(errors, cb.errors);

		return errors;
	}

	LightGrepPtr create() {
		return boost::make_shared<LightGrep>();
	}

} //namespace finder 
