#include <iostream>
#include <iomanip>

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

	if (argc != 1) {
		if (argc < 3) {
			printf("args required - name of shared memory object and name of done event");
			return -1;
		}

		AnsiString					ipc_name{ argv[1] };
		ipc::shared_memory_object	shdmem{ ipc::open_only, ipc_name.c_str(), ipc::read_only };
		ipc::mapped_region			region{ shdmem, ipc::read_only };
		ptrdiff_t					p{ reinterpret_cast<ptrdiff_t>(region.get_address()) };

		std::cout << std::hex << std::setfill('0') << std::setw(18) << p << std::endl;

		ipc::named_condition_any	done_event{ ipc::open_only, argv[2] };
		Mutex						done_mtx;
		Lock						lock(done_mtx);

		done_event.wait(lock);
	} else {
		while (1) {
			sleep(100);
		}
	}

	return 0;
}
