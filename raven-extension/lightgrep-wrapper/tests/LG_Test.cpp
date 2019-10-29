// LG_Test.cpp 
//

#include <boost/dll.hpp>
#include <boost/function.hpp>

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
		using		namespace boost;
		FilePath	bin_path{ boost::dll::program_location().parent_path() / LightGrep::BINARY_NAME };

		try
		{
			_creator = dll::import_alias<LightGrepPtr()>(bin_path, "create_instance", dll::load_mode::append_decorations);
			_worker = _creator();
			//std::cout << "loaded '" << _worker->name() << "' " << std::hex << _worker.get() << "\n";
		}
		catch (const std::exception & ex)
		{
			FAIL() << Ctrl(Color::FG_RED) << typeid(ex).name() << ": " << ex.what() << "(bin_path '" << bin_path.string() << "')" << Ctrl(Color::FG_DEFAULT);
		}
	}
	void TearDown() override {
		_worker.reset();
	}
};

Patterns		PATTERNS{ { u8"[^0-9]{2}" } };
WideString		TO_SEARCH{ L"*12" };

TEST_F(LG_Test, NotADigitUTF16BE) {
	AnsiStringArray	encodings{ u8"UTF-16BE" };
	MemoryRegion	search_region{ TO_SEARCH };
	CallbackImpl	cb(encodings, PATTERNS);

	EXPECT_FALSE((_err = _worker->setup(PATTERNS, encodings, Automaton::NFA)))
		<< Ctrl(Color::FG_RED) << _worker->to_string(_err) << Ctrl(Color::FG_DEFAULT);;
	EXPECT_FALSE((_err = _worker->search(search_region, 0, cb)))
		<< Ctrl(Color::FG_RED) << _worker->to_string(_err) << Ctrl(Color::FG_DEFAULT);;
	EXPECT_EQ(cb._hit_count[0], 0);
}

TEST_F(LG_Test, NotADigitUTF16LE) {
	AnsiStringArray	encodings{ u8"UTF-16LE" };
	MemoryRegion	search_region{ TO_SEARCH };
	CallbackImpl	cb(encodings, PATTERNS);

	EXPECT_FALSE((_err = _worker->setup(PATTERNS, encodings, Automaton::NFA)))
		<< Ctrl(Color::FG_RED) << _worker->to_string(_err) << Ctrl(Color::FG_DEFAULT);;
	EXPECT_FALSE((_err = _worker->search(search_region, 0, cb)))
		<< Ctrl(Color::FG_RED) << _worker->to_string(_err) << Ctrl(Color::FG_DEFAULT);;
	EXPECT_EQ(cb._hit_count[0], 0);
}

TEST_F(LG_Test, NotADigitUTF32LE) {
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

