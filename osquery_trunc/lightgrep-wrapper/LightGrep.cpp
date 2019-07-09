//LightGrep.cpp
#include "pch.h"

#include <memory>
#include <vector>

#include <boost/dll/alias.hpp>
#include <boost/make_shared.hpp>
#include <boost/algorithm/string.hpp>
#include <boost/range/iterator_range.hpp>
#include <boost/range/begin.hpp>
#include <boost/range/end.hpp>

#include "LightGrep.h"

#include "program.h"

using ArrCharPtrPtr = std::unique_ptr<const char* []>;

template<typename T>
inline T const* begin(Sequence<T> const& seq) {
	return seq._sequence;
}

template<typename T>
inline T const* end(Sequence<T> const& seq) {
	return seq._sequence + seq._length;
}

inline ArrCharPtrPtr c_str_arr(const std::vector<std::string>& vec) {
	const size_t	size = vec.size();
	ArrCharPtrPtr	arr(new const char* [size]);

	for (uint32_t i = 0; i < size; ++i) {
		arr[i] = vec[i].c_str();
	}
	return std::move(arr);
}


inline LG_ErrorPtr add_error(LG_ErrorPtr& err, LG_Error* e) {
	if (err)	err->Next = e;
	else		err = LG_ErrorPtr(e);

	return err;
}

inline LG_ErrorPtr add_error(LG_ErrorPtr& err, const char* msg, const char* pattern, const char* encodingChain, int index) {
	auto	dup{ [](const char* s) -> char* { return s ? std::strcpy(new char[std::strlen(s) + 1], s) : nullptr; } };

	try {
		add_error(err, new LG_Error{ dup(msg), dup(pattern), dup(encodingChain), nullptr, index, nullptr });
	}
	catch (...) {
		// ???
	}

	return err;
}

LightGrep::LightGrep()
	: _fsm			{ lg_create_fsm(0), lg_destroy_fsm }
	, _pattern_map	{ lg_create_pattern_map(0), lg_destroy_pattern_map }
{ }

LG_ErrorPtr LightGrep::setup(Sequence<PatternDef> const* patterns, Sequence<char> const* encodings, LG_ProgramOptions const * prog_opts) {
	using namespace boost;
	LG_ErrorPtr		err{ nullptr, lg_free_error };

	if (patterns) {
		using						CharFindIterator	= find_iterator<char const *>;
		std::vector<std::string>	enc_tokens;
		iterator_range<const char*>	rng{ encodings->_sequence, encodings->_sequence + encodings->_length };
		
		for (CharFindIterator it = make_find_iterator(rng, first_finder("\t", is_iequal())), end = CharFindIterator(); it != end; ++it) {
			enc_tokens.push_back(copy_range<std::string>(*it));
		}

		const ArrCharPtrPtr			def_encs{ c_str_arr(enc_tokens) };

		for (auto& pd : *patterns) {
			LG_Error			  * local_err{ nullptr };
			LG_KeyOptions			key_opts{ pd._kind == PatternKind::FixedString, pd._case_sensitive == CaseSensitive::No };

			lg_add_pattern_list(_fsm.get(), _pattern_map.get(), pd._pattern, nullptr, 
								def_encs.get(), enc_tokens.size(), &key_opts, &local_err);

			if (local_err)
				err = add_error(err, local_err);
		}

		_program = ProgramHandlePtr(lg_create_program(_fsm.get(), prog_opts), lg_destroy_program);
	}
	else
		err = add_error(err, "no patters", nullptr, nullptr, -1);

	return err;
}

char const * LightGrep::name() const {
	return "LightGrep";
}

LightGrepPtr LightGrep::create() {
	return boost::make_shared<LightGrep>();
}

BOOST_DLL_ALIAS(LightGrep::create, create_instance)
