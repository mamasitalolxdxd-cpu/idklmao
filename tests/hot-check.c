/*
 * Going on in another program: a stream is cut somewhere, all is written
 * (tsave) and read by a process that knows nothing (tload), and the rest of
 * the stream comes there. In the end it has what a terminal has that was
 * never cut: screens, scrollback, modes, links, a sequence cut in two.
 * Arguments: how many, and a number for others than the usual ones.
 */
#include "stubs.h"
#include <sys/mman.h>
#include <sys/wait.h>

static unsigned long long rs = 88172645463325252ULL;
static unsigned rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (unsigned)rs; }
static const char *pieces[] = {
	"\r\n", "\r\n", "\r\n", "\r", "\t", "\b", "\033[A", "\033[2B", "\033[5C", "\033[H", "\033[10;30H", "\033[K",
	"\033[2J", "\033[3J", "\033[L", "\033[M", "\033[3P", "\033[2@", "\033[1;31m", "\033[0m", "\033[7m", "\033[38;5;208m",
	"\033[48;2;1;2;3m", "\033[4:3m", "\033[58;5;9m", "\033[4h", "\033[4l", "\033[?6h", "\033[?6l", "\033[5;15r", "\033[r",
	"\033[?7l", "\033[?7h", "\033(0", "\033(B", "\016", "\017", "\0337", "\0338", "\033]0;title\007", "\033[?1049h",
	"\033[?1049l", "\033[?2004h", "\033[?1000h", "\033[?1006h", "\033[>1u", "\033[<u", "\033[=5u", "\033H", "\033[g",
	"\033]8;;https://example.org/a\033\\", "\033]8;id=7;http://b\033\\", "\033]8;;\033\\", "\033]133;A\033\\",
	"\033]133;C\033\\", "\xc3\xa9", "\xe6\x97\xa5\xe6\x9c\xac", "\xcc\x81", "\xf0\x9f\x98\x80", "\033D", "\033M", "\033[S",
	"\033[T", "\xd0\xbf\xd1\x80\xd0\xb8", "\033P+q544e\033\\", "\033]52;c;aGk=\007", "\033[?2026h", "\033[?2026l", "\033#8",
};
static char s[1 << 19];

static int
stream(void)
{
	int n = 0, len = rnd() % 8 ? rnd() % 6000 : rnd() % (sizeof(s) - 100), i, k;

	while (n < len) {
		if (rnd() % 3 == 0) {
			n += sprintf(s + n, "%s", pieces[rnd() % LEN(pieces)]);
		} else if (rnd() % 40 == 0) {
			for (i = rnd() % 60; i && n < len; i--)
				n += sprintf(s + n, "%u\r\n", rnd());
		} else {
			for (k = rnd() % 30; k; k--)
				s[n++] = ' ' + rnd() % 95;
		}
	}
	return n;
}

static void
feed(int from, int to)
{
	int n, w;

	for (; from < to; from += n) {
		n = MIN((int)sizeof(readbuf) - readlen, to - from);
		memcpy(readbuf + readlen, s + from, n);
		readlen += n;
		w = twrite(readbuf, readlen, 0);
		memmove(readbuf, readbuf + w, readlen -= w);
	}
}

static void
cells(FILE *f, const Glyph *g, int n)
{
	for (; n > 0; n--, g++)
		fprintf(f, "%x,%x,%x,%x,%x,%s ", g->u, g->mode, g->fg, g->bg, g->decor,
				g->link ? linkurl[g->link] : "");
	fputc('\n', f);
}

static void
dump(FILE *f)
{
	int y, i;
	Term *t = &term;

	twall();
	fprintf(f, "%d %d c %d %d %d m %x e %x t %d %d h %d l %x k %d %d %d %d sync %d shell %d saved %d %d %d %d\n", t->row,
			t->col, t->c.x, t->c.y, t->c.state, t->mode, t->esc, t->top, t->bot, t->histn, t->lastc, t->kbd[0],
			t->kbd[1], t->kbdn[0], t->kbdn[1], t->sync, t->shell, savedcur[0].x, savedcur[0].y, savedcur[1].x,
			savedcur[1].y);
	fprintf(f, "%.4s %d %d csi %.*s str %.*s\n", (char []){ '0' + t->trantbl[0], '0' + t->trantbl[1],
			'0' + t->trantbl[2], '0' + t->trantbl[3] }, t->charset, t->icharset,
			t->esc & ESC_CSI ? (int)csiescseq.len : 0, csiescseq.buf, t->esc & ESC_STR ? (int)strescseq.len : 0,
			strescseq.buf ? strescseq.buf : "");
	cells(f, &t->c.attr, 1);
	for (i = 0; i < t->col; i++)
		fprintf(f, "%d", t->tabs[i]);
	for (y = -t->histn; y < t->row; y++)
		cells(f, selline(y), t->col);
	for (y = 0; y < t->row; y++)
		cells(f, t->alt[y], t->col);
	fprintf(f, "rest %.*s\n", readlen, readbuf);
}

int
main(int argc, char *argv[])
{
	int r, n, cut, st, rounds = argc > 1 ? atoi(argv[1]) : 600, fds[3], i, row, col, size;
	char *a, *b;
	off_t la, lb;
	size_t most = 0;

	setlocale(LC_CTYPE, "C.UTF-8");
	rs += argc > 2 ? atoi(argv[2]) * 7919ULL : 0;
	cmdfd = open("/dev/null", O_RDWR);
	for (r = 0; r < rounds; r++) {
		n = stream();
		cut = rnd() % (n + 1);
		row = 2 + rnd() % 40;
		col = 2 + rnd() % 120;
		size = rnd() % 4 ? 10000 : rnd() % 3000;
		for (i = 0; i < 3; i++)
			fds[i] = memfd_create("hot", 0);
		if (fork() == 0) {
			/* never cut; and cut: written there */
			histsize = size;
			tnew(col, row);
			feed(0, cut);
			if (r % 3 == 0)
				while (tpack())
					;
			if (!hotwrite(fds[0]))
				_exit(1);
			tsave();
			if (!hotwritten())
				_exit(1);
			feed(cut, n);
			dump(fdopen(fds[1], "w"));
			exit(0);
		}
		wait(&st);
		if (st || lseek(fds[0], 0, SEEK_END) <= 0) {
			printf("hot-check: round %d: not written\n", r);
			return 1;
		}
		most = MAX(most, (size_t)lseek(fds[0], 0, SEEK_END));
		if (fork() == 0) {
			histsize = size;
			cmdfd = -1;
			if (!hotread(fds[0]) || !tload())
				_exit(1);
			hotreaddone();
			feed(cut, n);
			dump(fdopen(fds[2], "w"));
			exit(0);
		}
		wait(&st);
		la = lseek(fds[1], 0, SEEK_END);
		lb = lseek(fds[2], 0, SEEK_END);
		a = mmap(NULL, la + 1, PROT_READ, MAP_PRIVATE, fds[1], 0);
		b = mmap(NULL, lb + 1, PROT_READ, MAP_PRIVATE, fds[2], 0);
		if (st || la != lb || la <= 0 || memcmp(a, b, la)) {
			for (i = 0; i < la && i < lb && a[i] == b[i]; i++)
				;
			printf("hot-check: round %d (%dx%d, %d of %d bytes): ended %d, differs at %d:\n%.200s\n--\n%.200s\n", r,
					col, row, cut, n, st, i, a + MAX(i - 60, 0), lb > 0 ? b + MAX(i - 60, 0) : "");
			return 1;
		}
		munmap(a, la + 1);
		munmap(b, lb + 1);
		for (i = 0; i < 3; i++)
			close(fds[i]);
	}
	printf("hot-check: %d terminals went on in another program as if nothing was (up to %zu KB)\n", rounds, most >> 10);
	return 0;
}
