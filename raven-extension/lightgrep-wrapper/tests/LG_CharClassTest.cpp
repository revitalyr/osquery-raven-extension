//LG_CharClassTest.cpp
#include <string>
#include <vector>
#include <initializer_list>

#include "unicode/unistr.h"
#include "unicode/ucnv.h"

#include "encoders/encoderfactory.h"
#include "parser.h"
#include "nfabuilder.h"

#include "gtest/gtest.h"
#include "base_types.h"

using	namespace icu;

using	ConverterPtr= std::shared_ptr<UConverter>;
using	EncRanges	= std::vector<std::vector<ByteSet>>;
using	EncoderPtr	= std::shared_ptr<Encoder>;
using	Vertex_ID	= NFA::VertexDescriptor;

Vertex_ID const		ROOT_ID{ 0 };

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
				if(len > 0)
					cnt += find_paths(nfa, out, what + 1, len - 1);
		}
	}

	return cnt;
}

void check_path(NFA const & nfa, UnicodeString const &what, std::string const &encoding, size_t expected_cnt) {
	using			Buffer		= std::vector<char>;
	UErrorCode		status		{ U_ZERO_ERROR };
	ConverterPtr	conv		{ ucnv_open(encoding.c_str(), &status), ucnv_close };
	const UChar	  *	source		{ what.getBuffer() };
	const UChar	  *	sourceLimit	{ what.getBuffer() + what.length() };
	size_t			max_char_size{ 4 };
	Buffer			data_holder	(what.length() * max_char_size);
	char		  *	recorded	{ &data_holder[0] };
	char		  *	target		{ recorded };
	char		  *	targetLimit	{ target + data_holder.size() };

	ucnv_fromUnicode(conv.get(), &target, targetLimit, &source, sourceLimit, NULL, TRUE, &status);
	size_t			cnt			{ find_paths(nfa, ROOT_ID, recorded, std::distance(recorded, target)) };

	EXPECT_EQ(cnt, expected_cnt) << "what='" << what.toUTF8String(std::string());
}
/*
void check_paths(std::initializer_list<NFA> nfas, char const *what, size_t len, size_t expected_cnt) {
	std::vector<size_t>	cnts;

	for (auto const& nfa : nfas) {
		cnts.push_back(find_paths(nfa, ROOT_ID, what, len));
	}

	for(size_t i{ 0 }; i < cnts.size(); ++i)
		EXPECT_EQ(cnts[i], expected_cnt) << "what='" << what << "'(" << (int)what << "), i=" << i;
}
*/

TEST(LG_CharClassTest, TransitionNotDigitUTF16LE) {	
	NFABuilder		builder16;
	ParseTree		tree16;
	std::string		enc16{ "UTF-16LE" };

	do_build(&builder16, &tree16, enc16.c_str());

	check_path(*builder16.getFsm(), UnicodeString::fromUTF8("1"), enc16, 0);
	check_path(*builder16.getFsm(), UnicodeString::fromUTF8("a"), enc16, 1);
}

/*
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

	check_paths({*builder8.getFsm(), *builder16.getFsm(), *builder32.getFsm()}, '1', 0);
	check_paths({*builder8.getFsm(), *builder16.getFsm(), *builder32.getFsm()}, 'a', 1);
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
