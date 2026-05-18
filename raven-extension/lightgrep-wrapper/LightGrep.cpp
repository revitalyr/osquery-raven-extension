//LightGrep.cpp
#include "pch.h"

#include "lightgrep/util.h"

#include "LightGrep.h"
#include "RavenUtils.h"
#include "bin_obj.h"
#include "guards.h"

#include <unicode/udata.h>
#include <boost/thread/once.hpp>

void initICUData() {
#ifdef _WIN32
	// init icu data
	static boost::once_flag once = BOOST_ONCE_INIT;
	boost::call_once(once, [&]() {
		return res_to_file("icudata", [](void* buf, size_t size) -> bool {
			UErrorCode  status = U_ZERO_ERROR;
			udata_setCommonData(buf, &status);
			assert(status == U_ZERO_ERROR);
			return true;
		});
	});
#endif
}

namespace finder {
	LightGrep::LightGrep()
		: _prog(lg_create_program(0))
	{}

	LightGrep::~LightGrep() {
		if (_prog) {
			lg_destroy_program(_prog);
		}
	}

	ErrorInfo::Ptr LightGrep::setup(Patterns const& patterns, Automaton automaton) {
		using namespace		boost;
		using namespace		raven_utils_ns;
		ErrorInfo::Ptr		errors;

		try {
			uint32_t label = 0;
			LG_Error* err = 0;
			LG_HFSM fsm = lg_create_fsm(0);
			destroy_guard fsm_guard( [&fsm]() { lg_destroy_fsm(fsm); } );

			for (auto const& pd : patterns) {

				LG_KeyOptions opt = { 0 };
				opt.CaseInsensitive = (pd._case_sensitive == CaseSensitive::No);
				opt.FixedString = (pd._kind == PatternKind::FixedString);
				opt.UnicodeMode = false;

				auto hPattern = lg_create_pattern();
				destroy_guard pattern_guard( [&hPattern]() { lg_destroy_pattern(hPattern); } );
				if (!lg_parse_pattern(hPattern, pd._pattern.c_str(), &opt, &err)) {
					if (err) {
						errors = ErrorInfo::append(errors, ErrorInfo::create(err->Message));
						lg_free_error(err);
						continue;
					}
				}

				for (auto const& encoding : pd._encodings) {
					if (!lg_add_pattern(fsm, _prog, hPattern, encoding.c_str(), label++, &err)) {
						if (err) {
							errors = ErrorInfo::append(errors, ErrorInfo::create(err->Message));
							lg_free_error(err);
						}
					}
				}
			}

			LG_ProgramOptions opts = { automaton == Automaton::DFA };
			if (!lg_compile_program(fsm, _prog, &opts)) {
				errors = ErrorInfo::append(errors, ErrorInfo::create("lg_compile_program() failed"));
			}
		}
 		catch (std::exception const& ex) {
			errors = ErrorInfo::append(errors, ErrorInfo::create(ex));
		}

		return errors;
	}

	ErrorInfo::Ptr LightGrep::setup(std::string const& pattern_list, Automaton automaton) {
		using namespace		boost;
		using namespace		raven_utils_ns;
		ErrorInfo::Ptr		errors;

		try {
			uint32_t label = 0;
			LG_Error* err = 0;
			LG_HFSM fsm = lg_create_fsm(0);
			destroy_guard fsm_guard( [&fsm]() { lg_destroy_fsm(fsm); } );
			const char* defEncoding[] = { "UTF-8" };
			LG_KeyOptions defOpts{ /*FixedString*/ 0, /*CaseInsensitive*/ 0, /*UnicodeMode*/0 };

			if (lg_add_pattern_list(fsm, _prog, pattern_list.c_str(), "pattern_list", defEncoding, 1, &defOpts, &err)) {
				if (err) {
					errors = ErrorInfo::append(errors, ErrorInfo::create(err->Message));
					lg_free_error(err);
				}
			}

			if (!errors) {
				LG_ProgramOptions opts = { automaton == Automaton::DFA };
				if (!lg_compile_program(fsm, _prog, &opts)) {
					errors = ErrorInfo::append(errors, ErrorInfo::create("lg_compile_program() failed"));
				}
			}
		}
		catch (std::exception const& ex) {
			errors = ErrorInfo::append(errors, ErrorInfo::create(ex));
		}

		return errors;
	}

	ErrorInfo::Ptr	 LightGrep::search(MemoryRegion const& region, uint64_t start_offset, void* user_data, LG_HITCALLBACK_FN callback_fn) {
		using namespace		raven_utils_ns;
		ErrorInfo::Ptr		errors;

		try {
			LG_ContextOptions ctxOpts = { 0, 0 };
			LG_HCONTEXT searcher = lg_create_context(_prog, &ctxOpts);
			lg_reset_context(searcher);
			lg_search(searcher, boost::begin(region), boost::end(region), 0, user_data, callback_fn);
			lg_destroy_context(searcher);
		}
		catch (std::exception const& ex) {
			errors = ErrorInfo::append(errors, ErrorInfo::create(ex));
		}

		return errors;
	}

	struct CallbackAdapter {
		LG_HPROGRAM&		_prog;
		MemoryRegion const&	_region;
		uint64_t			_start_offset;
		size_t				_context_bytes;
		Callback&			_callback;
		ErrorInfo::Ptr		_errors;

		static std::string generate_context(CallbackAdapter& self, const LG_SearchHit* const hit) {
			std::stringstream ss;
			auto Buf = self._region.begin();
			auto BufLen = self._region.end() - self._region.begin();

			// bounds of the hit in the buffer, clipped to buffer bounds
			const char* const hbeg = Buf + (hit->Start < self._start_offset ? 0 : hit->Start - self._start_offset);
			const char* const hend = Buf + std::min(hit->End - self._start_offset, static_cast<uint64_t>(BufLen));

			// beginning of context
			const char* const cbeg = std::max(hbeg - self._context_bytes, Buf);
			// end of context
			const char* const cend = std::min(hend + self._context_bytes, self._region.end());

			// transcode the context to UTF-8
			LG_Error* err = nullptr;
			LG_Window inner{ hit->Start, hit->End }, outer, dh;
			const char* utf8 = nullptr;
			const LG_PatternInfo* info = lg_pattern_info(const_cast<ProgramHandle*>(self._prog), hit->KeywordIndex);
			auto decoder(lg_create_decoder());
			destroy_guard decoder_guard([&decoder]() {
				lg_destroy_decoder(decoder);
			});

			lg_hit_context(
				decoder,
				cbeg, cend,
				self._start_offset + (cbeg - Buf),
				&inner,
				info->EncodingChain,
				cend - cbeg,
				0xFFFD,
				&utf8, &outer, &dh, &err
			);

			std::unique_ptr<const char[], void(*)(const char*)> utf8_ptr(
				utf8, &lg_free_hit_context_string
			);

			if (err) {
				ss << err->Message;
				lg_free_error(err);
				return ss.str();
			}

			const char* utf8_end = utf8 + std::strlen(utf8);
			const char esc[] = "\t\n\r";
			for (const char* c = utf8; c != utf8_end; c++) {
				ss << static_cast<char>(isgraph(*c) ? *c : '.');
			}

			return ss.str();
		}

		static void	adapter(void* userData, const LG_SearchHit* const hit) {
			CallbackAdapter& self = *reinterpret_cast<CallbackAdapter*>(userData);

			try {
				const LG_PatternInfo* info = lg_pattern_info(self._prog, hit->KeywordIndex);
				auto context = self._context_bytes > 0 ? generate_context(self, hit) : "";
				self._callback(self._region, hit, info, context);
			}
			catch (std::exception const& ex) {
				self._errors = ErrorInfo::append(self._errors, ErrorInfo::create(ex));
			}
		}
	};

	ErrorInfo::Ptr	LightGrep::search(MemoryRegion const& region, uint64_t start_offset, Callback& callback, size_t context_bytes) {
		CallbackAdapter		cb{ _prog, region, start_offset, context_bytes, callback };
		ErrorInfo::Ptr		errors = search(region, start_offset, &cb, CallbackAdapter::adapter);

		if (cb._errors)
			errors = ErrorInfo::append(errors, cb._errors);

		return errors;
	}

	LightGrepPtr create() {
		return boost::make_shared<LightGrep>();
	}

} //namespace finder 
