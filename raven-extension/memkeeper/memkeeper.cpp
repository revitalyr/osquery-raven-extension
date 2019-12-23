#include <iostream>

#include <boost/interprocess/shared_memory_object.hpp>
#include <boost/interprocess/mapped_region.hpp>
#include <boost/interprocess/sync/interprocess_mutex.hpp>
#include <boost/interprocess/sync/named_condition_any.hpp>
#include <boost/interprocess/sync/scoped_lock.hpp>

#include "base_types.h"

#ifdef _WIN32
#define sleep _sleep
#else
#include <unistd.h>
#endif

namespace	ipc = boost::interprocess;
using		Mutex = ipc::interprocess_mutex;
using		Lock = ipc::scoped_lock<Mutex>;

int main(int argc, char* argv[]) {

	if (argc < 2) {
		printf("arg1 required - name of shared memory object");
		return -1;
	}

	char const				  *	ipc_name{ argv[1] };
	ipc::shared_memory_object	shdmem{ ipc::open_only, ipc_name, ipc::read_only };
	ipc::mapped_region			region{ shdmem, ipc::read_only };

	std::cout << "0x" << region.get_address() << std::endl;

	ipc::named_condition_any	done_event{ ipc::open_only, ipc_name };
	Mutex						done_mtx;
	Lock						lock(done_mtx);

	done_event.wait(lock);

	return 0;
}
