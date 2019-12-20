#include <iostream>

#include "base_types.h"

#ifdef _WIN32
#define sleep _sleep
#else
#include <unistd.h>
#endif

int main(int argc, char* argv[])
{
	if (argc < 2) {
		printf("arg1 required - string to store in memory");
		return -1;
	}

	for (int i = 1; i < argc; i++) {
		AnsiString	s{ argv[i] };
		size_t		N{ s.length() + 1 };
		void	  *	p = malloc(N);

		memcpy(p, s.c_str(), N);

		std::cout << "0x" << p << std::endl;
	}

	while (1) {
		sleep(100);
	}

	return 0;
}
