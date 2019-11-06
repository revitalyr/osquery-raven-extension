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

	ErrorInfo::Ptr LightGrep::setup(Patterns const& patterns, AnsiStringArray const& encodings, Automaton automaton) {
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
						for (auto const& encoding : encodings) {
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
		char const		  *	start{ boost::begin(region) };
		char const		  *	end{ boost::end(region) };
		LG_ContextOptions	options{ start_offset,  dist2uint64::convert(std::distance(start, end)) };
#ifndef DEBUGGING_LightGrep
		LG_ContextOptions *	options_ptr = nullptr;
#else
		LG_ContextOptions *	options_ptr = &options;

		std::cerr << region << std::endl;
#endif //DEBUGGING_LightGrep

		if (_program) {
			_context = ContextHandlePtr{ lg_create_context(_program.get(), options_ptr), lg_destroy_context };

			lg_search(_context.get(), start, end, start_offset, user_data, callback_fn);
			lg_closeout_search(_context.get(), user_data, callback_fn);
		}
		else
			err = add_error(err, "no program", nullptr, nullptr, -1);

		return err;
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

	LG_ErrorPtr LightGrep::search(MemoryRegion const& region, uint64_t start_offset, Callback& callback) {
		using		std::placeholders::_1;
		using		std::placeholders::_2;
		using		LG_CB = void(void*, const LG_SearchHit * const);

		struct CallbackAdapter {
			MemoryRegion const& _region;
			LG_ErrorPtr			_err;

			void	adapter(void* userData, const LG_SearchHit* const hit) {
								try {
									(*reinterpret_cast<Callback*>(userData))(_region, hit->Start, hit->End, hit->KeywordIndex);
								}
								catch (std::exception const& ex) {
									add_error(_err, ex, nullptr);
								}
							}
		}	cb{ region };

		CallbackT<LG_CB>::	func = std::bind(&CallbackAdapter::adapter, &cb, _1, _2);
		LG_HITCALLBACK_FN	func = CallbackT<LG_CB>::callback;
		LG_ErrorPtr			result = search(region, start_offset, static_cast<void*>(&callback), func);

		if (cb._err)
			add_error(result, to_string(cb._err).c_str(), nullptr, nullptr, -1);

		return result;
	}

	AnsiString LightGrep::to_string(LG_ErrorPtr err) {
		return ::to_string(err.get());
	}

	char const* LightGrep::name() const {
		return "LightGrep";
	}

	PatternMapHandle LightGrep::get_pmap_h() const {
		return *_pattern_map;
	}

	LightGrepPtr create() {
		return boost::make_shared<LightGrep>();
	}

} //namespace finder 
