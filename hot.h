/*
 * A running terminal goes on as another version of itself: `underterm
 * --update` (see wl-port/hot.c). What it knows is written to memory as
 * pieces with a name. A piece of structs brings the names, places and sizes
 * of their fields: another version, whose structs differ, takes those it has
 * too and leaves the others as they are.
 *
 * HOTFORMAT is the newest way of writing this version reads. It grows when
 * what is inside a field means something else than before (PRow, say), and
 * then the old meaning has to be understood as well.
 */
#ifndef HOT_H
#define HOT_H
#include <stddef.h>
#include <stdint.h>

#define HOTFORMAT 1

typedef struct {
	char name[24];
	uint32_t at, size;
} HotField;
#define HF(t, f) { #f, offsetof(t, f), sizeof(((t *)0)->f) }

typedef struct {
	const unsigned char *d;
	const HotField *f;
	uint32_t nf, size;
	size_t n;
} HotPiece;

int hotwrite(int fd);           /* from here on hotput writes there */
int hotwritten(void);           /* all of it is there */
void hotbegin(const char *name, size_t size, size_t n, const HotField *f, int nf);
void hotmore(const void *p, size_t len);
void hotput(const char *name, const void *p, size_t size, size_t n,
		const HotField *f, int nf);
int hotread(int fd);            /* from here on hotfind looks there */
void hotreaddone(void);
int hotfind(const char *name, HotPiece *h); /* the next one of that name */
size_t hotcopy(const HotPiece *h, size_t from, void *p, size_t size, size_t n,
		const HotField *f, int nf);
size_t hotget(const char *name, void *p, size_t size, size_t n,
		const HotField *f, int nf);
void hotkeep(int fd);           /* stays open in the next program */

int ttyhold(void);
void tsave(void);
int tload(void);
int ttyresume(void);
int tsized(int col, int row);
void gr_save(void);
void gr_load(void);
#endif
