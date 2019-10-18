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

#define	private	friend struct CrackVM; private
#include "vm.h"
#undef	private

#include "gtest/gtest.h"

#include "base_types.h"
#include "UniConv.h"

using	namespace icu;

using	EncRanges	= std::vector<std::vector<ByteSet>>;
using	EncoderPtr	= std::shared_ptr<Encoder>;
using	Vertex_ID	= NFA::VertexDescriptor;

Vertex_ID const		ROOT_ID{ 0 };

void do_build(NFA *nfa, ParseTree *tree, char const *enc) {
	EncoderFactory	encoder_factory;
	NFAOptimizer	optimizer;
	NFABuilder		builder;
	bool			fixed{ false };
	bool			insensitive{ false };
	AnsiString		expr{ "[^0-9]{3}" };
	Pattern			pattern{ expr.c_str(), fixed, insensitive, enc };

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

size_t find_paths(NFA const& nfa, Vertex_ID head, char const *what, size_t len) {
	ByteSet			bs;
	size_t			cnt{ 0 };

	for (size_t i{ 0 }, N{ nfa.outDegree(head) }; i < N; ++i) {
		Vertex_ID		out{ nfa.outVertex(head, i) };
		Glushkov const&	vertex{ nfa[out] };
		
		vertex.Trans->getBytes(bs);

		if (bs[*what]) {
			if (vertex.IsMatch) {
				++cnt;
				std::cerr << "match " << vertex.label() << std::endl;
			}
			else
				if(len > 1)
					cnt += find_paths(nfa, out, what + 1, len - 1);
		}
	}

	return cnt;
}

void check_path(NFA const & nfa, AnsiString const &what, AnsiString const &encoding, size_t expected_cnt) {
	using			namespace	raven_utils_ns;
	using			Buffer		= UniConv::Buffer;

	UniConv			conv		{ encoding };
	Buffer			data_holder	{ conv.fromUTF8(what) };
	size_t			cnt			{ find_paths(nfa, ROOT_ID, data_holder.data(), data_holder.size()) };

	EXPECT_EQ(cnt, expected_cnt) << "what='" << what;
}

struct CrackVM {
	static void _executeFrame(Vm &vm, const Instruction* const base, const char* const cur, const uint64_t offset) {
		vm._executeFrame(vm.Active.begin(), base, (byte*)cur, offset);
		std::cout << "'" << cur << "'\n";
		for(auto const & t : vm.Active)
			std::cout << t.Label << ": (" << t.Start << ", " << (t.End == Thread::NONE ? "" : std::to_string(t.End)) <<  "\n";
	}
};

TEST(LG_CharClassTest, ProgramNotDigitUTF16LE) {
	NFA				nfa16{ 1 };
	ParseTree		tree16;
	ProgramPtr		program;
	AnsiString		enc16{ "UTF-16LE" };

	do_build(&nfa16, &tree16, enc16.c_str());
	program = Compiler::createProgram(nfa16);
	std::cout << "\n" << *program << std::endl;

	Vm				vm{ program };

	CrackVM::_executeFrame(vm, &(*program)[0], "1", 0);
	CrackVM::_executeFrame(vm, &(*program)[0], "a", 0);
}

TEST(LG_CharClassTest, TransitionNotDigitUTF16LE) {	
	NFA				nfa16{ 1 };
	ParseTree		tree16;
	AnsiString		enc16{ "UTF-16LE" };

	do_build(&nfa16, &tree16, enc16.c_str());

	check_path(nfa16, "123", enc16, 0);
	check_path(nfa16, "abc", enc16, 1);
}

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
