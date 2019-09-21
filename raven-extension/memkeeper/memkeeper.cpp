#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define sleep _sleep
#define POINTER "0x%p"
#else
#include <unistd.h>
#define POINTER "%p"
#endif

int main(int argc, char* argv[])
{
	if (argc < 2) {
		printf("arg1 required - string to store in memory");
		return -1;
	}

	for (int i = 1; i < argc; i++) {

		char* s = argv[i];
		char* p = (char*)malloc(strlen(s) + 1);
		memcpy(p, s, strlen(s) + 1);

		printf(POINTER "\n", p);
		fflush(stdout);
	}

	while (1) {
		sleep(100);
	}

	return 0;
}
