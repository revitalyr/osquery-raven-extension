// LG_Test.cpp 
//

#include <boost/dll.hpp>
#include <boost/function.hpp>

#include "rangeset.h"
#include "byteset.h"
#include "encoders/utf16.h"

#include "gtest/gtest.h"

#include "lg_tests_utils.h"
#include "LightGrep.h"
#include "UniConv.h"
#include "colored_ostream.h"

using namespace raven_color_ns;
using namespace finder;

struct LG_Test
	: public ::testing::Test
{
	using			Creator = boost::function<LightGrepPtr()>;
	Creator			_creator;
	LightGrepPtr	_worker;
	LG_ErrorPtr		_err;

	void SetUp() override {
		using namespace boost;
		try
		{
			_worker = finder::create();
			//std::cout << "loaded '" << _worker->name() << "' " << std::hex << _worker.get() << "\n";
		}
		catch (const std::exception & ex)
		{
			FAIL() << Ctrl(Color::FG_RED) << typeid(ex).name() << ": " << ex.what() << Ctrl(Color::FG_DEFAULT);
		}
	}
	void TearDown() override {
		_worker.reset();
	}
};

Patterns		PATTERNS{ { u8"[^0-9]{2}" } };
WideString		TO_SEARCH{ L"*12" };

TEST_F(LG_Test, DISABLED_NotADigitUTF16BE) {
	AnsiStringArray	encodings{ u8"UTF-16BE" };
	MemoryRegion	search_region{ TO_SEARCH };
	CallbackImpl	cb(encodings, PATTERNS);

	EXPECT_FALSE((_err = _worker->setup(PATTERNS, encodings, Automaton::NFA)))
		<< Ctrl(Color::FG_RED) << _worker->to_string(_err) << Ctrl(Color::FG_DEFAULT);;
	EXPECT_FALSE((_err = _worker->search(search_region, 0, cb)))
		<< Ctrl(Color::FG_RED) << _worker->to_string(_err) << Ctrl(Color::FG_DEFAULT);;
	EXPECT_EQ(cb._hit_count[0], 0);
}

TEST_F(LG_Test, DISABLED_NotADigitUTF16LE) {
	AnsiStringArray	encodings{ u8"UTF-16LE" };
	MemoryRegion	search_region{ TO_SEARCH };
	CallbackImpl	cb(encodings, PATTERNS);

	EXPECT_FALSE((_err = _worker->setup(PATTERNS, encodings, Automaton::NFA)))
		<< Ctrl(Color::FG_RED) << _worker->to_string(_err) << Ctrl(Color::FG_DEFAULT);;
	EXPECT_FALSE((_err = _worker->search(search_region, 0, cb)))
		<< Ctrl(Color::FG_RED) << _worker->to_string(_err) << Ctrl(Color::FG_DEFAULT);;
	EXPECT_EQ(cb._hit_count[0], 0);
}

TEST_F(LG_Test, DISABLED_NotADigitUTF32LE) {
	using namespace raven_utils_ns;
	AnsiStringArray	encodings{ u8"UTF-32LE" };
	MemoryRegion	search_region{ UniConv{ encodings[0] }.fromUTF16LE(TO_SEARCH) };
	CallbackImpl	cb(encodings, PATTERNS);

	EXPECT_FALSE((_err = _worker->setup(PATTERNS, encodings, Automaton::NFA)))
		<< Ctrl(Color::FG_RED) << _worker->to_string(_err) << Ctrl(Color::FG_DEFAULT);;
	EXPECT_FALSE((_err = _worker->search(search_region, 0, cb)))
		<< Ctrl(Color::FG_RED) << _worker->to_string(_err) << Ctrl(Color::FG_DEFAULT);;
	EXPECT_EQ(cb._hit_count[0], 0);
}

TEST_F(LG_Test, CollapsedEncodingRanges) {
	using namespace raven_utils_ns;
	using			EncRange = std::vector<ByteSet>;
	using			EncRanges = std::vector<EncRange>;
	UTF16LE			encoder;
	UnicodeSet		uset{ encoder.validCodePoints() };
	EncRanges		enc_ranges;

	encoder.write(uset, enc_ranges);

	for (size_t range_no{ 0 }; range_no < enc_ranges.size(); ++range_no) {
		std::cout << "range: " << range_no << ", range:\n";
		for (auto const& range : enc_ranges[range_no])
			std::cout << "  " << range << "\n";
	}
}