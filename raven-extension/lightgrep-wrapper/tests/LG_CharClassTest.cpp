//LG_CharClassTest.cpp
#include "encoders/encoderfactory.h"

#include "gtest/gtest.h"
#include "base_types.h"

using	EncRanges	= std::vector<std::vector<ByteSet>>;
using	EncoderPtr	= std::shared_ptr<Encoder>;

inline std::ostream& operator<<(std::ostream& out, EncRanges const& enc_ranges) {
	for (size_t range_no = 0; range_no < enc_ranges.size(); ++range_no) {
		auto const&	byte_sets{ enc_ranges[range_no] };

		out << "\nrange " << range_no << ":" ;
		for (size_t byte_set_no = 0; byte_set_no < byte_sets.size(); ++byte_set_no) {
			ByteSet	const & bits{ byte_sets[byte_set_no] };

			out << "\nbyte_set " << byte_set_no << ":";
			for (size_t i = 0; i < bits.size(); ++i) {
				out << (i % 32 ? ' ' : '\n') << bits[i] ; 
			}
		}
	}
	return out;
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
