//LG_CharClassTest.cpp
#include <string>

#include "encoders/encoderfactory.h"
#include "parser.h"
#include "nfabuilder.h"

#include "gtest/gtest.h"
#include "base_types.h"

using	EncRanges	= std::vector<std::vector<ByteSet>>;
using	EncoderPtr	= std::shared_ptr<Encoder>;
using	Vertex_ID	= NFA::VertexDescriptor;

void do_build(NFABuilder* builder, ParseTree *tree, char const *enc) {
	EncoderFactory	encoder_factory;
	bool			fixed{ false };
	bool			insensitive{ false };
	std::string		expr{ "[^0-9]" };
	Pattern			pattern{ expr.c_str(), fixed, insensitive, enc };

	std::cout << enc << "\n";
	ASSERT_TRUE(parse(pattern, *tree));

	builder->setCurLabel(0);
	builder->setEncoder(encoder_factory.get(enc));
	ASSERT_TRUE(builder->build(*tree));

}

size_t find_paths(NFA const& nfa, Vertex_ID head, char what) {
	ByteSet		bs;
	size_t		cnt{ 0 };

	for (size_t i{ 0 }; i < nfa.outDegree(head); ++i) {
		Vertex_ID		out{ nfa.outVertex(head, i) };
		Glushkov const&	vertex{ nfa[out] };
		
		vertex.Trans->getBytes(bs);

		if (!bs[what]) {
			if (vertex.IsMatch) 
				++cnt;
			else				
				cnt += find_paths(nfa, out, what);
		}
	}

	return cnt;
}

TEST(LG_CharClassTest, NFA_builder8_16_32) {
	NFABuilder		builder8, builder16, builder32;
	ParseTree		tree8, tree16, tree32;
	std::string		enc8{ "UTF-8" };
	std::string		enc16{ "UTF-16LE" };
	std::string		enc32{ "UTF-32LE" };

	do_build(&builder8,  &tree8,  enc8.c_str());
	do_build(&builder16, &tree16, enc16.c_str());
	do_build(&builder32, &tree32, enc32.c_str());

	ASSERT_EQ(tree8,  tree16);
	ASSERT_EQ(tree16, tree32);

	size_t			cnt8 = find_paths(*builder8.getFsm(), 0, '1');
	size_t			cnt16 = find_paths(*builder16.getFsm(), 0, '1');
	size_t			cnt32 = find_paths(*builder32.getFsm(), 0, '1');
}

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
