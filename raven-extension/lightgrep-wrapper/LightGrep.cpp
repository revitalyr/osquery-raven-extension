//LightGrep.cpp
#include "pch.h"

#include "LightGrep.h"
#include "RavenUtils.h"

//#define	DEBUGGING_LightGrep

#ifdef DEBUGGING_LightGrep
#	include "utility.h"
#	include "Pipe_IPC.h"

#	define	TRACE_PIPENAME	"LightgrepMem"
#	define	PIPESIZE		1024
#endif // DEBUGGING_LightGrep


using	ArrCharPtrPtr = std::unique_ptr<const char* []>;

namespace {
	using namespace finder;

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
			std::ostringstream	buf;
			buf << "\n" << *(_program) << "\n";
			writeGraphviz(buf, *fsm.Fsm);
			raven_ipc_ns::Pipe{ TRACE_PIPENAME, PIPESIZE }.send(buf.str(), Seconds(1));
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

	struct CallbackAdapter {
		MemoryRegion const&	_region;
		Callback		  &	_callback;
		ErrorInfo::Ptr		_errors;

		static void	adapter(void* userData, const LG_SearchHit* const hit) {
			CallbackAdapter& self = *reinterpret_cast<CallbackAdapter*>(userData);

			try {

				self._callback(self._region, hit->Start, hit->End, hit->KeywordIndex);
			}
			catch (std::exception const& ex) {
				self._errors = ErrorInfo::append(self._errors, ErrorInfo::create(ex));
			}
		}
	};

	ErrorInfo::Ptr	LightGrep::search(MemoryRegion const& region, uint64_t start_offset, Callback& callback) {
		CallbackAdapter		cb{ region, callback };
		ErrorInfo::Ptr		errors = search(region, start_offset, &cb, CallbackAdapter::adapter);

		if (cb._errors)
			errors = ErrorInfo::append(errors, cb._errors);

		return errors;
	}

	LightGrepPtr create() {
		return boost::make_shared<LightGrep>();
	}

} //namespace finder 
