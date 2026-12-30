/* Writing and reading the pieces of hot.h. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>

#include "hot.h"

typedef struct {
	char magic[4];
	char name[20];
	uint32_t nf, size;
	uint64_t n;
	uint64_t len;   /* of all of it, this too */
} Head;

static FILE *out;
static struct {
	unsigned char *d;
	size_t len, at;
} in;

int
hotwrite(int fd)
{
	return (out = fdopen(dup(fd), "w")) != NULL;
}

int
hotwritten(void)
{
	int bad = fflush(out) || ferror(out);

	return !(fclose(out) || bad);
}

void
hotmore(const void *p, size_t len)
{
	if (len)
		fwrite(p, 1, len, out);
}

/* size * n bytes follow by hotmore, and then the next hotbegin pads them. */
void
hotbegin(const char *name, size_t size, size_t n, const HotField *f, int nf)
{
	static const char none[8];
	Head h = { "HOT1", "", nf, size, n, 0 };

	hotmore(none, -ftell(out) & 7);
	strncpy(h.name, name, sizeof(h.name) - 1);
	h.len = (sizeof(h) + nf * sizeof(*f) + size * n + 7) & ~(uint64_t)7;
	hotmore(&h, sizeof(h));
	hotmore(f, nf * sizeof(*f));
}

void
hotput(const char *name, const void *p, size_t size, size_t n,
		const HotField *f, int nf)
{
	hotbegin(name, size, n, f, nf);
	hotmore(p, size * n);
}

int
hotread(int fd)
{
	struct stat st;

	in.at = 0;
	if (fstat(fd, &st) < 0 || st.st_size == 0)
		return 0;
	in.len = st.st_size;
	in.d = mmap(NULL, in.len, PROT_READ, MAP_PRIVATE, fd, 0);
	if (in.d == MAP_FAILED)
		in.d = NULL;
	return in.d != NULL;
}

void
hotreaddone(void)
{
	if (in.d)
		munmap(in.d, in.len);
	in.d = NULL;
}

/* They are asked for in the order they were written, mostly: it looks on
 * from the last one, and then from the start. */
int
hotfind(const char *name, HotPiece *p)
{
	const Head *h;
	size_t at = in.at;
	int again = 0;

	memset(p, 0, sizeof(*p));
	while (in.d) {
		h = (const Head *)(in.d + at);
		if (at + sizeof(*h) > in.len || memcmp(h->magic, "HOT1", 4)) {
			if (again++)
				return 0;
			at = 0;
			continue;
		}
		if (!strncmp(h->name, name, sizeof(h->name))) {
			p->f = (const HotField *)(h + 1);
			p->nf = h->nf;
			p->size = h->size;
			p->n = h->n;
			p->d = (const unsigned char *)(p->f + p->nf);
			in.at = at + h->len;
			return p->d + p->size * p->n <= in.d + in.len;
		}
		at += h->len;
		if (again && at >= in.at)
			return 0;
	}
	return 0;
}

/* Things from..from+n of the piece, as far as there are any: how many. */
size_t
hotcopy(const HotPiece *h, size_t from, void *to, size_t size, size_t n,
		const HotField *f, int nf)
{
	const unsigned char *s = h->d + from * h->size;
	unsigned char *d = to;
	size_t i, k, m;

	if (from >= h->n)
		return 0;
	n = n < h->n - from ? n : h->n - from;
	if (!nf) {
		if (h->size != size)
			return 0;
		memcpy(d, s, n * size);
		return n;
	}
	for (k = 0; k < (size_t)nf; k++) {
		for (m = 0; m < h->nf && strncmp(h->f[m].name, f[k].name,
				sizeof(f->name)); m++)
			;
		if (m == h->nf || h->f[m].size != f[k].size)
			continue;
		for (i = 0; i < n; i++)
			memcpy(d + i * size + f[k].at, s + i * h->size + h->f[m].at,
					f[k].size);
	}
	return n;
}

size_t
hotget(const char *name, void *p, size_t size, size_t n,
		const HotField *f, int nf)
{
	HotPiece h;

	return hotfind(name, &h) ? hotcopy(&h, 0, p, size, n, f, nf) : 0;
}

void
hotkeep(int fd)
{
	if (fd >= 0)
		fcntl(fd, F_SETFD, 0);
}
