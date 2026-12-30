#include "stubs.h"
/*
 * A selection dragged on through a program that scrolls by itself: the text
 * copied is what went by, with neither the header nor the status line in it,
 * however far the program scrolls at a time and however it draws that.
 */
#define FAIL(...) do { fprintf(stderr, __VA_ARGS__); fprintf(stderr, "\n"); exit(1); } while (0)
#define LINES 4000

static unsigned long long rs = 88172645463325252ULL;
static unsigned rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (unsigned)rs; }
static void feed(const char *s) { int n = strlen(s), k = 0, w; while (k < n) { w = twrite(s + k, n - k, 0); if (!w) break; k += w; } }

static char text[LINES][64];
static int rows, top, head, foot, spin;

/* the program: a header, its text, a status line that always changes */
static void
page(void)
{
	char b[256];
	int i, h = rows - head - foot;

	feed("\033[H");
	for (i = 0; i < head; i++)
		feed("\033[7m header \033[0m\033[K\r\n");
	for (i = 0; i < h; i++) {
		snprintf(b, sizeof(b), "%s\033[K%s", text[top + i], i + 1 < h || foot ? "\r\n" : "");
		feed(b);
	}
	if (foot) {
		snprintf(b, sizeof(b), "status %d of %d %c\033[K", top, LINES, "|/-\\"[spin++ & 3]);
		feed(b);
	}
}

/* the same by scrolling the terminal's rows, as less does */
static void
roll(int by)
{
	char b[256];
	int i, a = head + 1, z = rows - foot;

	snprintf(b, sizeof(b), "\033[%d;%dr", a, z);
	feed(b);
	for (i = 0; i < abs(by); i++) {
		if (by < 0)
			snprintf(b, sizeof(b), "\033[%dH\033M%s\033[K", a, text[--top]);
		else
			snprintf(b, sizeof(b), "\033[%dH\n%s\033[K", z, text[++top + z - a]);
		feed(b);
	}
	feed("\033[r");
}

int
main(int argc, char **argv)
{
	static char want[1 << 20];
	int r, i, a, b, x, h, y, by, dir, moves, line, got, last, kept, lost = 0;
	char *s, *w;

	setlocale(LC_CTYPE, "C.UTF-8");
	for (i = argc > 1 ? atoi(argv[1]) : 0; i > 0; i--) /* other ones */
		rs = rs * 6364136223846793005ULL + 1;
	for (r = 0; r < 3000; r++) {
		selinit();
		rows = 12 + rnd() % 40;
		if (!r)
			tnew(40 + rnd() % 60, rows);
		else /* (the one there is: 3000 of them take gigabytes) */
			treset(), tresize(40 + rnd() % 60, rows);
		for (i = 0; i < LINES; i++) {
			if (rnd() % 5 == 0)
				text[i][0] = '\0';
			else
				snprintf(text[i], sizeof(text[i]), "%d %x", i, rnd() % 7 ? rnd() : 0);
		}
		head = rnd() % 3, foot = rnd() % 3 ? 1 : 0, h = rows - head - foot;
		top = 1500 + rnd() % 500;
		feed("\033[?1049lbefore\r\n\033[?1049h");
		page();
		y = head + rnd() % h, x = 0;
		line = top + y - head;
		selstart(x, y, 0);
		dir = rnd() % 2 ? 1 : -1;
		selextend(x, dir > 0 ? 0 : rows - 1, SEL_REGULAR, 0);
		if (!selfollow())
			FAIL("round %d: not followed", r);
		moves = 1 + rnd() % 60;
		last = rnd() % 2;
		for (i = 0, got = 0; i < moves; i++) {
			by = 1 + rnd() % 3;
			/* (now and then back a little) */
			if (rnd() % 12 == 0)
				by = -by;
			by *= -dir;
			if (last) {
				roll(by);
				if (foot && rnd() % 2) { feed("\033[999H"); feed("other status\033[K"); }
			} else {
				top += by;
				page();
			}
			/* by the rows with text that stay it is seen how far it went */
			for (y = MAX(top, top - by), kept = 0; y < MIN(top, top - by) + h; y++)
				kept += text[y][0] != '\0';
			y = selshift();
			if (y != -by && kept * 2 >= h - kept)
				FAIL("round %d: scrolled by %d, seen %d (%d of %d rows stay)", r, by, -y, kept, h);
			if (y != -by)
				goto next;
			got = 1;
			selextend(x, dir > 0 ? 0 : rows - 1, SEL_REGULAR, 0);
			/* something else changes */
			if (foot && rnd() % 4 == 0) {
				feed("\033[999H\033[K* busy");
				if (selshift())
					FAIL("round %d: a status line scrolled", r);
			}
		}
		selextend(x, dir > 0 ? 0 : rows - 1, SEL_REGULAR, 1);
		selfollowed();
		/* from where the button was pressed to the pointer: on the
		 * first or last row, or past them if something is there */
		a = b = line;
		last = 1; /* so much of the last row */
		if (dir > 0 && line >= top)
			a = top;
		else if (dir > 0)
			b = head ? top - 1 : top, last = head ? 63 : 1;
		else if (line <= top + h - 1)
			b = top + h - 1, last = foot ? 63 : 1;
		else
			a = foot ? top + h : top + h - 1;
		for (w = want, i = a; i <= b; i++)
			w += sprintf(w, "%.*s\n", i == b ? last : 63, text[i]);
		/* (empty rows at the ends count for nothing: that one which was
		 * empty before and after has scrolled too is not to be seen) */
		for (w = want + strlen(want); w > want && w[-1] == '\n'; *--w = '\0')
			;
		s = getsel();
		/* (empty rows at the ends count for nothing: that one which was
		 * empty before and after has scrolled too is not to be seen) */
		for (w = want + strlen(want); w > want && w[-1] == '\n'; *--w = '\0')
			;
		for (w = s + (s ? strlen(s) : 0); w > s && w[-1] == '\n'; *--w = '\0')
			;
		w = want + strspn(want, "\n");
		if (!s || strcmp(s + strspn(s, "\n"), w))
			FAIL("round %d (dir %d, header %d, status %d): copied\n%s\nand not\n%s", r, dir, head, foot, s ? s : "nothing", want);
		free(s);
		/* what the program writes later ends the selection, if some of
		 * it is on the screen; and so does the end of the program */
		for (y = got = 0; y < rows; y++)
			got |= tselected(0, y) || tselected(term.col - 1, y);
		if (r % 2)
			page();
		else
			feed("\033[?1049l"), got = 1;
		if (got && (sdoc.row || sdoc.on || sel.ob.x != -1))
			FAIL("round %d: the text is kept", r);
next:
		lost += i < moves;
		selfollowed();
		selclear();
	}
	if (lost > 3)
		FAIL("%d not followed", lost);
	printf("model-follow: %d selections dragged through a program as they should be\n", r);
	return 0;
}
