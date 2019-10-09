//LG_CharClassTest.cpp
#include "encoders/encoderfactory.h"

#include "gtest/gtest.h"

using	EncRanges	= std::vector<std::vector<ByteSet>>;
using	EncoderPtr	= std::shared_ptr<Encoder>;

TEST(LG_CharClassTest, UTF32) {
	EncoderFactory	enc_fact;
	EncRanges		enc_ranges;
	EncoderPtr		enc{ enc_fact.get("UTF-32LE") };
	UnicodeSet		code_points{ {0, 0}, {0, 0x30}, {0x31, 0x3A}, {0x3B, 0x110000} };
	UnicodeSet		uset{ code_points & enc->validCodePoints() };

	enc->write(uset, enc_ranges);

/*
	for (auto vect_it : enc_ranges) {
		for (auto byte_set_it : vect_it) {
			for (auto bit_it : byte_set_it) {
				std::clog << bit_it; 
			}
		}
	}
*/
}
