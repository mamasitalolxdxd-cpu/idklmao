/*
 * The tty a program gets from ttynew: a backspace in a line that the kernel
 * edits (cat, read, a password prompt) takes away a whole character, not the
 * last byte of it.
 */
#define main pump_main
#include "pump-check.c"
#undef main

int main(void)
{
	static char *args[] = { "/bin/sh", "-c",
		"printf ready; IFS= read -r l; printf '[%s]' \"$l\"; sleep 10", NULL };
	/* a letter of 2, 3 and 4 bytes, each typed and taken back */
	static const char keys[] = "a\xc3\xa9\177b\xe6\xbc\xa2\177c\xf0\x9f\x98\x80\177d\r";
	char got[4096];
	size_t len = 0;
	int typed = 0, bad = 1;

	if (!setlocale(LC_CTYPE, "C.UTF-8"))
		return 1;
	tnew(80, 24);
	signal(SIGCHLD, SIG_DFL);
	ttynew(NULL, "/bin/sh", NULL, args);
	signal(SIGCHLD, SIG_DFL);
	for (;;) {
		struct pollfd f = { cmdfd, POLLIN, 0 };
		ssize_t n;

		if (poll(&f, 1, 5000) <= 0 || (n = read(cmdfd, got + len, sizeof(got) - 1 - len)) <= 0)
			break;
		got[len += n] = '\0';
		if (!typed && strstr(got, "ready")) {
			typed = 1;
			if (write(cmdfd, keys, sizeof(keys) - 1) != sizeof(keys) - 1)
				break;
		}
		if (strchr(got, ']')) {
			bad = !strstr(got, "[abcd]");
			break;
		}
	}
	kill(pid, SIGKILL);
	if (bad) {
		puts("tty-check: a backspace left part of a character");
		return 1;
	}
	puts("tty-check: a backspace takes away a whole character");
	return 0;
}
