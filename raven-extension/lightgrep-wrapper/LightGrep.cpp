//LightGrep.cpp
#include "pch.h"

#include "parser.h"
#include "program.h"
#include "parsetree.h"
#include "unparser.h"
#include "pattern.h"
#include "utility.h"
#include "handles.h"

#include <memory>
#include <vector>

#include <boost/dll/alias.hpp>
#include <boost/algorithm/string.hpp>
#include <boost/range/iterator_range.hpp>
#include <boost/range/begin.hpp>
#include <boost/range/end.hpp>

#include "LightGrep.h"
#include "RavenUtils.h"

#define	DEBUGGING_LightGrep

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


	inline LG_ErrorPtr add_error(LG_ErrorPtr& err, LG_Error* e) {
		if (err) {

			if (LG_Error * next = err->Next) {
				for (; next->Next; next = next->Next)
					;
				next->Next = e;
			}
			else
				err->Next = e;
		}
		else
			err = LG_ErrorPtr(e);

		return err;
	}

	inline LG_ErrorPtr add_error(LG_ErrorPtr& err, const char* msg, const char* pattern, const char* encodingChain, int index) {
		try {
			err = add_error(err, new LG_Error{ dup(msg), dup(pattern), dup(encodingChain), nullptr, index, nullptr });
		}
		catch (...) {
			// ???
		}

		return err;
	}

	inline LG_ErrorPtr add_error(LG_ErrorPtr& err, std::exception const& ex, char const * pattern) {
		AnsiString		msg{ "Exception " };

		((msg += typeid(ex).name()) += ": ") += ex.what();
		err = add_error(err, msg.c_str(), pattern, nullptr, -1);

		return err;
	}

	bool	is_valid_pattern(AnsiString const& expr, LG_KeyOptions const& key_opts, LG_Error **err) {
		Pattern		pattern{ expr, key_opts.FixedString != 0, key_opts.CaseInsensitive != 0 };
		ParseTree	tree;

		if (parse(pattern, tree)) {
			if (tree.Root	&& tree.Root->Child.Left
#ifdef _WIN32
							&& !IsBadReadPtr(tree.Root->Child.Left, sizeof(int))
#endif
               ) 
			{
#ifdef DEBUGGING_LightGrep
				AnsiString	buf{ unparse(tree) };
				std::cout << buf << std::endl;
#endif // DEBUGGING_LightGrep
			}
			else
				*err = new LG_Error{ dup("Bad ParseTree"), dup(expr.c_str()), dup(pattern.Encoding.c_str()), nullptr, 0, nullptr };
		}
		else
			*err = new LG_Error{ dup("Could not parse"), dup(expr.c_str()), dup(pattern.Encoding.c_str()), nullptr, 0, nullptr };
		
		return *err == nullptr;
	}

}

namespace finder {
	AnsiString	to_string(LG_Error const* err) {
		std::ostringstream	buf;

		for (; err; err = err->Next)
			buf << "pattern #" << err->Index << ": " << err->Message << '\n';

		return buf.str();
	}

	LightGrep::LightGrep()
		: _pattern_map{ lg_create_pattern_map(0), lg_destroy_pattern_map }
	{ }

	LG_ErrorPtr LightGrep::setup(Patterns const& patterns, AnsiStringArray const& encodings, Automaton automaton) {
		using namespace		boost;
		using namespace		raven_utils_ns;
		LG_ErrorPtr			err{ nullptr, lg_free_error };

		try {
			ArrCharPtrPtr	encoding_ptrs{ c_str_arr(encodings) };

			_fsm = FSMHandlePtr{ lg_create_fsm(0), lg_destroy_fsm };

			for (auto const& pd : patterns) {
				LG_Error	  *	local_err{ nullptr };
				LG_KeyOptions	key_opts{ pd._kind == PatternKind::FixedString, pd._case_sensitive == CaseSensitive::No };

				try {
					if (!is_valid_pattern(pd._pattern, key_opts, &local_err)) {
						err = add_error(err, local_err);
					}
					else {
						lg_add_pattern_list(_fsm.get(), _pattern_map.get(), pd._pattern.c_str(), nullptr,
											encoding_ptrs.get(), size_t2uint::convert(encodings.size()), &key_opts, &local_err);

						if (local_err)
							err = add_error(err, local_err);
					}
				}
				catch (std::exception const& ex) {
					err = add_error(err, ex, pd._pattern.c_str());
				}
			}

			if (!err) {
				LG_ProgramOptions	prog_opts{ automaton == Automaton::DFA };
				_program = ProgramHandlePtr(lg_create_program(_fsm.get(), &prog_opts), lg_destroy_program);
			}

#ifdef DEBUGGING_LightGrep
			std::cerr << "\n" << *(_program->Impl) << "\n";
			writeGraphviz(std::cerr, *(_fsm->Impl->Fsm));
#endif //DEBUGGING_LightGrep

			_fsm.reset();
		}
		catch (std::exception const& ex) {
			err = add_error(err, ex, nullptr);
		}

		return err;
	}

	LG_ErrorPtr LightGrep::search(MemoryRegion const& region, uint64_t start_offset, void* user_data, LG_HITCALLBACK_FN callback_fn) {
		using namespace		raven_utils_ns;
		LG_ErrorPtr			err{ nullptr, lg_free_error };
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

BOOST_DLL_ALIAS(finder::create, create_instance)
