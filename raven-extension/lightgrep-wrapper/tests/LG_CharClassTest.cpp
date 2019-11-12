//LG_CharClassTest.cpp
#include <string>
#include <vector>
#include <initializer_list>

#include "encoders/encoderfactory.h"
#include "parser.h"
#include "nfabuilder.h"
#include "nfaoptimizer.h"
#include "compiler.h"
#include "program.h"
#include "handles.h"
#include "lightgrep/api.h"

#define	private	friend struct CrackVM; private
#include "vm.h"
#undef	private

#include "gtest/gtest.h"

#include "base_types.h"
#include "RavenUtils.h"
#include "UniConv.h"

using	namespace icu;
using	namespace raven_utils_ns;

using	EncRanges	= std::vector<std::vector<ByteSet>>;
using	Vertex_ID	= NFA::VertexDescriptor;

Vertex_ID const		ROOT_ID{ 0 };
AnsiString const	ENC16LE{ "UTF-16LE" };
UniConv				uni_conv{ ENC16LE };
AnsiString const	RE_PATTERN{ "[^0-9]{2}" };
CharBuffer			ACCEPT_TEXT{ uni_conv.fromUTF8("ab") };
CharBuffer			REJECT_TEXT{ uni_conv.fromUTF8("*12") };

void do_build(NFA *nfa, ParseTree *tree, char const *enc) {
	EncoderFactory	encoder_factory;
	NFAOptimizer	optimizer;
	NFABuilder		builder;
	bool			fixed{ false };
	bool			insensitive{ false };
	Pattern			pattern{ RE_PATTERN.c_str(), fixed, insensitive, enc };

	std::cout << enc << "\n";
	ASSERT_TRUE(parse(pattern, *tree));

	builder.setCurLabel(0);
	builder.setEncoder(encoder_factory.get(enc));
	ASSERT_TRUE(builder.build(*tree));
	ASSERT_GE(builder.getFsm()->verticesSize(), 2) << "No valid patterns were parsed";
	optimizer.pruneBranches(*builder.getFsm());
	nfa->TransFac = builder.getTransFac();
	optimizer.mergeIntoFSM(*nfa, *builder.getFsm());
	optimizer.labelGuardStates(*nfa);
}

struct Step {
	Vertex_ID	_vert;
	AnsiString	_label;
				Step(Vertex_ID vert, AnsiString	label) : _vert(vert), _label(label) {}
	friend 
	std::ostream& operator<<(std::ostream& out, Step const& step) {
		return out << "{ " << step._vert << ", " << step._label << "}";
	}
};
using			Path = std::list<Step>;
enum class		PathEmpty { Yes, No };


Path find_path(NFA const& nfa, Vertex_ID head, char const *what, size_t len) {
	ByteSet		bs;
	Path		path;

	for (size_t i{ 0 }, N{ nfa.outDegree(head) }; i < N; ++i) {
		Vertex_ID		out{ nfa.outVertex(head, i) };
		Glushkov const&	vertex{ nfa[out] };
		std::ostream	hexcout(std::clog.rdbuf());

		vertex.Trans->getBytes(bs);

		hexcout << "\non vertex " << out << " test " << std::showbase << std::hex << std::setw(2) << (int)*what << ": ";
		if (bs[*what]) {
			hexcout << "yes";
			if (vertex.IsMatch) {
				path.emplace_front(out, vertex.label());
				hexcout << "\nmatch " << vertex.label() << std::endl;
			}
			else
				if (len > 1) {
					path.splice(path.end(), find_path(nfa, out, what + 1, len - 1));
					if(!path.empty())
						path.emplace_back(out, vertex.label());
				}
		}
		else
			hexcout << "no";
	}

	return path;
}

void check_path(NFA const & nfa, CharBuffer const &what, AnsiString const &encoding, PathEmpty expected) {
	Path		path{ find_path(nfa, ROOT_ID, what.data(), what.size()) };
	PathEmpty	having{ path.empty() ? PathEmpty::Yes : PathEmpty::No };

	std::clog << "\ntesting: '" << what << "'";
	EXPECT_EQ(having, expected);

	if (!path.empty()) {
		std::clog << "found:\n";
		for (auto const& step : path)
			std::clog << step << "\n";
	}
}

#if 0
TEST(LG_CharClassTest, CompareProgramsNotDigitUTF16LE) {
	LG_HPATTERNMAP		pmap{ lg_create_pattern_map(1) };
	LG_HFSM				fsm = lg_create_fsm(0);
	LG_HPATTERN			pattern = lg_create_pattern();
	LG_KeyOptions		keyOpts{ /*.FixedString=*/ 0, /*.CaseInsensitive=*/ 0 };
	LG_Error* err{ nullptr };

	lg_parse_pattern(pattern, RE_PATTERN.c_str(), &keyOpts, &err);
	ASSERT_EQ(err, nullptr) << err->Message;
	lg_add_pattern(fsm, pmap, pattern, ENC16LE.c_str(), &err);
	ASSERT_EQ(err, nullptr) << err->Message;

	LG_ProgramOptions	opts{ /*.Determinize=*/ 0 };
	LG_HPROGRAM			prog{ lg_create_program(fsm, &opts) };

	lg_destroy_pattern(pattern);
	lg_destroy_fsm(fsm);

	NFA					nfa16{ 1 };
	ParseTree			tree16;
	ProgramPtr			program;

	do_build(&nfa16, &tree16, ENC16LE.c_str());
	program = Compiler::createProgram(nfa16);

	ASSERT_EQ(*program, *(prog->Impl));
}
#endif

TEST(LG_CharClassTest, SearchNotDigitUTF16LE) {
	LG_HPATTERNMAP		pmap{ lg_create_pattern_map(1) };
	LG_HFSM				fsm = lg_create_fsm(0);
	LG_HPATTERN			pattern = lg_create_pattern();
	LG_KeyOptions		keyOpts{ /*.FixedString=*/ 0, /*.CaseInsensitive=*/ 0 };
	LG_Error		  *	err{ nullptr };

	lg_parse_pattern(pattern, RE_PATTERN.c_str(), &keyOpts, &err);
	ASSERT_EQ(err, nullptr) << err->Message;
	lg_add_pattern(fsm, pmap, pattern, ENC16LE.c_str(), &err);
	ASSERT_EQ(err, nullptr) << err->Message;

	LG_ProgramOptions	opts{ /*.Determinize=*/ 0};
	LG_HPROGRAM			prog{ lg_create_program(fsm, &opts) };
	LG_ContextOptions	ctxOpts;
	LG_HCONTEXT			searcher{ lg_create_context(prog, &ctxOpts) };
	bool				recd{ false };

	lg_destroy_pattern(pattern);
	lg_destroy_fsm(fsm);

	lg_starts_with(searcher, ACCEPT_TEXT.data(), ACCEPT_TEXT.data() + ACCEPT_TEXT.size(), 0,
				   &recd,
				   [](void* u_data, const LG_SearchHit* const ) { 
						*reinterpret_cast<bool*> (u_data) = true; 
				   });
	EXPECT_EQ(recd, true) << " ACCEPT_TEXT: '" << ACCEPT_TEXT.data() << "', re: '" << RE_PATTERN << "'";

	recd = false;
	lg_starts_with(searcher, REJECT_TEXT.data(), REJECT_TEXT.data() + REJECT_TEXT.size(), 0,
				   &recd,
				   [](void* u_data, const LG_SearchHit* const hit) {
					   *reinterpret_cast<bool*> (u_data) = true;
				   });
	EXPECT_EQ(recd, false) << " REJECT_TEXT: '" << REJECT_TEXT.data() << "', re: '" << RE_PATTERN << "'";
}

#if 0
//
// Vm::_executeFrame, Vm::_cleanup()
// is not defined under Linux (they are inline).
//
struct CrackVM {
	static void _executeFrame(Vm& vm, ProgramPtr program, CharBuffer const& search_area) {
		//std::cout << "'" << search_area << "'\n";
		for (uint64_t offset{ 0 }; offset < search_area.size(); ++offset) {
			vm._executeFrame(vm.Active.begin(), &(*program)[0], (byte*)&search_area[offset], offset);
			for (auto const& t : vm.Active)
				if (t.End != Thread::NONE) {
					std::cout << "offset: " << offset << "\n";
					std::cout << /*t.Id << */" (" << t.Label << "): (" << t.Start << ", " << t.End << "]\n";
				}

			vm._cleanup();
		}
	}
};

TEST(LG_CharClassTest, DISABLED_ProgramNotDigitUTF16LE) {
	NFA				nfa16{ 1 };
	ParseTree		tree16;
	ProgramPtr		program;

	do_build(&nfa16, &tree16, ENC16LE.c_str());
	program = Compiler::createProgram(nfa16);
	std::cout << "\n" << *program << std::endl;

	Vm				vm{ program };

	CrackVM::_executeFrame(vm, program, ACCEPT_TEXT);
	CrackVM::_executeFrame(vm, program, REJECT_TEXT);
}
#endif

TEST(LG_CharClassTest, TransitionNotDigitUTF16LE) {
	NFA				nfa16{ 1 };
	ParseTree		tree16;

	do_build(&nfa16, &tree16, ENC16LE.c_str());

	check_path(nfa16, REJECT_TEXT, ENC16LE, PathEmpty::Yes);
	check_path(nfa16, ACCEPT_TEXT, ENC16LE, PathEmpty::No);
}

#if 0

struct EncNFA {
	NFA& _nfa;
	AnsiString		_encoding;

	EncNFA(NFA& nfa, AnsiString const& encoding)
		: _nfa{ nfa }
		, _encoding{ encoding }
	{	}
};

void check_paths(std::initializer_list<EncNFA> nfas, AnsiString const& what, size_t expected_cnt) {
	for (auto const& nfa : nfas) {
		check_path(nfa._nfa, what, nfa._encoding, expected_cnt);
	}
}

/*
TEST(LG_CharClassTest, NFA_builder8_16_32) {
	NFABuilder		builder8, builder16, builder32;
	ParseTree		tree8, tree16, tree32;
	AnsiString		enc8{ "UTF-8" };
	AnsiString		enc16{ "UTF-16LE" };
	AnsiString		enc32{ "UTF-32LE" };

	do_build(&builder8,  &tree8,  enc8.c_str());
	do_build(&builder16, &tree16, enc16.c_str());
	do_build(&builder32, &tree32, enc32.c_str());

	ASSERT_EQ(tree8,  tree16);
	ASSERT_EQ(tree16, tree32);

	check_paths({{*builder8.getFsm(), enc8}, 
				{*builder16.getFsm(), enc16},  
				{*builder32.getFsm(), enc32} }, 
				"0", 0);
	check_paths({ {*builder8.getFsm(), enc8},
				{*builder16.getFsm(), enc16},
				{*builder32.getFsm(), enc32} },
				"A", 1);
}
*/

TEST(LG_CharClassTest, utf8_16_32) {
	auto			remove_empty{ [] (EncRanges &ranges) { 
										for(auto &byte_sets : ranges) {
											auto new_end {std::remove_if(byte_sets.begin(), byte_sets.end(),
														  [](ByteSet const& byte_set) {
																			 return byte_set.count() == 1;
																		 })
														};
														byte_sets.erase(new_end, byte_sets.end());
										}}
								};
	EncoderFactory	enc_fact;
	EncRanges		enc_ranges8, enc_ranges16, enc_ranges32;
	UnicodeSet		code_points{ {'0', '9' + 1} };
	EncoderPtr		enc8{ enc_fact.get("UTF-8") };
	UnicodeSet		uset8{ code_points & enc8->validCodePoints() };
	EncoderPtr		enc16{ enc_fact.get("UTF-16LE") };
	UnicodeSet		uset16{ code_points & enc16->validCodePoints() };
	EncoderPtr		enc32{ enc_fact.get("UTF-32LE") };
	UnicodeSet		uset32{ code_points & enc32->validCodePoints() };

	enc8->write(uset8, enc_ranges8);		remove_empty(enc_ranges8);
	enc16->write(uset16, enc_ranges16);		remove_empty(enc_ranges16);
	enc32->write(uset32, enc_ranges32);		remove_empty(enc_ranges32);

	EXPECT_EQ(enc_ranges8, enc_ranges16);
	EXPECT_EQ(enc_ranges8, enc_ranges32);
	EXPECT_EQ(enc_ranges16, enc_ranges32);
}
#endif
