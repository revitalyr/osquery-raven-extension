//TestEnv.cpp
#include "tests_pch.h"

#include "TestEnv.h"

TestEnv	* TestEnv::instance{ nullptr };

TestEnv::TestEnv() { 
	AnsiString	ev_name{ event_name() };
	ipc::named_condition::remove(ev_name.c_str());
	_done_event = std::make_unique<EventPtr::element_type>(ipc::create_only, ev_name.c_str());
}

AnsiString TestEnv::event_name() const {
	AnsiString		name{ shared_name() };
	return name += "_ev_done";
}

char const* TestEnv::shared_name() const {
	if (_shared_name.empty()) {
		AnsiString	& name{ const_cast<TestEnv&>(*this)._shared_name };
		name = typeid(this).name();
		name = std::regex_replace(name, std::regex("[^a-zA-Z0-9]+"), "_");
	}
	return _shared_name.c_str();
}

void TestEnv::SetUp() {
	ipc::shared_memory_object::remove(shared_name());
	_shared_mem = SharedMem(ipc::create_only, shared_name(), ipc::read_write);

	_listener = std::make_unique<NotifierPtr::element_type>(
					[this] (AnsiString const& msg) { 
						_report_pipe.push_back(msg); 
					});
}

void TestEnv::TearDown() {
	if (_done_event) {
		_done_event->notify_all();
		_done_event.reset();
	}

	if (_listener) {
		_listener->stop();
		_listener.reset();
	}

	_shared_mem = SharedMem();
	ipc::shared_memory_object::remove(typeid(this).name());
	ipc::named_condition::remove(shared_name());
}

