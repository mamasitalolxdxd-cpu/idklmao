/* See LICENSE for license details. */
/*
 * kitty.conf read as settings of ours ("kitty-config" in the config): what has
 * a counterpart here is taken, the rest of it (tabs, layouts, ...) is passed
 * over. A part of settings.h, which it uses.
 */

#include <glob.h>

static char kittyfile[4][PATH_MAX]; /* the files read, links followed */
static int kittyfiles;

/* What is only known at the end of the files. */
static struct {
	char font[256];
	double size;            /* 0: not set */
	double beam, underline; /* thickness, in pt */
	char mod[64];           /* kitty_mod */
} kitty;

static void
kittyset(const char *name, const char *fmt, ...)
{
	char v[1024];
	va_list ap;
	int i;

	va_start(ap, fmt);
	vsnprintf(v, sizeof(v), fmt, ap);
	va_end(ap);
	for (i = 0; i < (int)LEN(settings) && strcmp(name, settings[i].name); i++)
		;
	nobad = 1;
	if (i < (int)LEN(settings))
		setsetting(&settings[i], v, "", 0);
	nobad = 0;
}

/* pt as pixels at scale 1 */
static int
ptpx(double pt)
{
	return MAX(pt, 0) * 96 / 72 + 0.5;
}

/* The word at *s, ended and stepped over with the blanks after it. */
static char *
word(char **s)
{
	char *w = *s;

	*s += strcspn(*s, " \t");
	if (**s)
		*(*s)++ = '\0';
	*s += strspn(*s, " \t");
	return w;
}

/* "ctrl+shift+c copy_to_clipboard" */
static void
kittymap(char *v)
{
	static const struct { const char *name, *arg, *is; } acts[] = {
		{ "copy_to_clipboard",       "",   "copy" },
		{ "copy_or_interrupt",       "",   "copy-or-interrupt" },
		{ "copy_and_clear_or_interrupt", "", "copy-or-interrupt" },
		{ "paste_from_clipboard",    "",   "paste" },
		{ "paste_from_selection",    "",   "paste-selection" },
		{ "scroll_line_up",          "",   "scroll-up 1" },
		{ "scroll_line_down",        "",   "scroll-down 1" },
		{ "scroll_page_up",          "",   "page-up" },
		{ "scroll_page_down",        "",   "page-down" },
		{ "scroll_home",             "",   "scroll-top" },
		{ "scroll_end",              "",   "scroll-bottom" },
		{ "scroll_to_prompt",        "-1", "prompt-up" },
		{ "scroll_to_prompt",        "",   "prompt-up" },
		{ "scroll_to_prompt",        "1",  "prompt-down" },
		{ "show_scrollback",         "",   "search" },
		{ "search_scrollback",       "",   "search" },
		{ "clear_terminal",          "scrollback active", "clear-scrollback" },
		{ "no_op",                   "",   "none" },
	};
	static const struct { const char *name, *is; } mods[] = {
		{ "opt+", "alt+" }, { "option+", "alt+" }, { "cmd+", "super+" },
		{ "command+", "super+" },
	};
	char key[128] = "", line[1024], *spec, *act, *p;
	double d;
	int i;

	if (*v == '-') /* only in some windows, or a mode */
		return;
	spec = word(&v);
	act = word(&v);
	if (strchr(spec, '>') || !*act) /* one key after another */
		return;
	while ((p = strchr(spec, '+')) && p[1]) {
		p++;
		for (i = 0; i < (int)LEN(mods) && strncasecmp(spec, mods[i].name,
				strlen(mods[i].name)); i++)
			;
		if (!strncasecmp(spec, "kitty_mod+", 10))
			snprintf(line, sizeof(line), "%s+", kitty.mod);
		else if (i < (int)LEN(mods))
			snprintf(line, sizeof(line), "%s", mods[i].is);
		else
			snprintf(line, sizeof(line), "%.*s", (int)(p - spec), spec);
		if (strlen(key) + strlen(line) >= sizeof(key))
			return;
		strcat(key, line);
		spec = p;
	}
	if (strlen(key) + strlen(spec) >= sizeof(key))
		return;
	p = key + strlen(key);
	strcpy(p, spec);
	for (; *p && p[1]; p++) {
		if (*p == '_') /* page_up */
			*p = '-';
	}

	line[0] = '\0';
	if (!strcmp(act, "change_font_size")) {
		if (strcmp(word(&v), "all") && !*v)
			return;
		d = strtod(v, &p);
		if (p == v)
			return;
		if (*v == '+' || *v == '-')
			snprintf(line, sizeof(line), "%s zoom-%s %g", key,
			         *v == '+' ? "in" : "out", fabs(d) * 96 / 72);
		else if (d == 0 || d == kitty.size)
			snprintf(line, sizeof(line), "%s zoom-reset", key);
	} else if (!strcmp(act, "send_text")) {
		word(&v); /* all, normal, application */
		if (*v)
			snprintf(line, sizeof(line), "%s send %s", key, v);
	} else {
		for (i = 0; i < (int)LEN(acts); i++) {
			if (!strcmp(act, acts[i].name) && !strcmp(v, acts[i].arg)) {
				snprintf(line, sizeof(line), "%s %s", key, acts[i].is);
				break;
			}
		}
	}
	if (!line[0])
		return;
	nobad = 1;
	addbinding("", 0, 0, line);
	nobad = 0;
}

/* The name of a font as Fontconfig reads it. */
static void
kittyfont(char *v)
{
	char *p, *w = kitty.font, end;

	if ((p = strstr(v, "family="))) { /* family="Fira Code" style=... */
		v = p + 7;
		end = *v == '"' || *v == '\'' ? *v++ : ' ';
		if ((p = strchr(v, end)))
			*p = '\0';
	}
	if (!strcmp(v, "auto"))
		v = "monospace";
	for (; *v && w < kitty.font + sizeof(kitty.font) - 2; v++) {
		if (strchr("\\-:,", *v))
			*w++ = '\\';
		*w++ = *v;
	}
	*w = '\0';
}

static void
kittyoption(char *key, char *v)
{
	/* those that are only called otherwise */
	static const struct { const char *name, *is; } same[] = {
		{ "scrollback_lines", "scrollback" },
		{ "background_opacity", "background-opacity" },
		{ "background_tint", "background-tint" },
		{ "cursor_stop_blinking_after", "cursor-blink-stop" },
		{ "cursor_trail", "cursor-trail" },
		{ "cursor_trail_start_threshold", "cursor-trail-distance" },
		{ "shell", "shell" },
	};
	double d = strtod(v, NULL), e;
	char *p;
	int i;

	nobad = 1;
	i = colorline(filecol[0], key, v, "", 0);
	nobad = 0;
	if (i) {
		;
	} else if (!strcmp(key, "map")) {
		kittymap(v);
	} else if (!strcmp(key, "kitty_mod")) {
		snprintf(kitty.mod, sizeof(kitty.mod), "%s", v);
	} else if (!strcmp(key, "font_family")) {
		kittyfont(v);
	} else if (!strcmp(key, "font_size")) {
		kitty.size = d;
	} else if (!strcmp(key, "modify_font")) {
		key = word(&v);
		d = strtod(v, &p);
		if (*p == '%' && (!strcmp(key, "cell_width") || !strcmp(key, "cell_height")))
			kittyset(key[5] == 'w' ? "cell-width" : "cell-height", "%g", d / 100);
	} else if (!strcmp(key, "disable_ligatures")) {
		kittyset("ligatures", strcmp(v, "always") ? "true" : "false");
	} else if (!strcmp(key, "cursor_shape")) {
		kittyset("cursor-shape", "%s", strcmp(v, "beam") ? v : "bar");
	} else if (!strcmp(key, "cursor_beam_thickness")) {
		kitty.beam = d;
	} else if (!strcmp(key, "cursor_underline_thickness")) {
		kitty.underline = d;
	} else if (!strcmp(key, "cursor_blink_interval")) {
		kittyset("cursor-blink", d ? "true" : "false");
		if (d)
			kittyset("cursor-blink-time", "%d", d < 0 ? 500 :
			         (int)MIN(MAX(d * 1000, 50), 10000));
	} else if (!strcmp(key, "cursor_trail_decay")) {
		if (sscanf(v, "%lf %lf", &d, &e) == 2) {
			kittyset("cursor-trail-fast", "%g", d);
			kittyset("cursor-trail-slow", "%g", e);
		}
	} else if (!strcmp(key, "scrollback_lines") && (d < 0 || d > 10000000)) {
		kittyset("scrollback", "10000000"); /* (without an end) */
	} else if (!strcmp(key, "wheel_scroll_multiplier")) {
		kittyset("wheel-lines", "%d", (int)MAX(fabs(d) + 0.5, 1));
	} else if (!strcmp(key, "background_blur")) {
		kittyset("background-blur", d > 0 ? "true" : "false");
	} else if (!strcmp(key, "window_padding_width")) {
		/* all, or top and side(s), or top, right, bottom and left */
		if ((i = sscanf(v, "%lf %lf", &d, &e)) >= 1) {
			kittyset("padding-y", "%d", ptpx(d));
			kittyset("padding-x", "%d", ptpx(i > 1 ? e : d));
		}
	} else if (!strcmp(key, "hide_window_decorations")) {
		kittyset("title-bar", strcmp(v, "yes") && strcmp(v, "titlebar-only") ?
		         "true" : "false");
	} else if (!strcmp(key, "click_interval")) {
		if (d > 0)
			kittyset("double-click-time", "%d", (int)(d * 1000));
	} else if (!strcmp(key, "placement_strategy")) {
		kittyset("align-x", strstr(v, "left") ? "0" : strstr(v, "right") ? "100" : "50");
		kittyset("align-y", strstr(v, "top") ? "0" : strstr(v, "bottom") ? "100" : "50");
	} else if (!strcmp(key, "open_url_with")) {
		if (strcmp(v, "default"))
			kittyset("link-open", "%s", v);
	} else if (!strcmp(key, "initial_window_width")) {
		if (v[strspn(v, "0123456789")] == 'c')
			kittyset("columns", "%d", (int)d);
	} else if (!strcmp(key, "initial_window_height")) {
		if (v[strspn(v, "0123456789")] == 'c')
			kittyset("rows", "%d", (int)d);
	} else {
		for (i = 0; i < (int)LEN(same); i++) {
			if (!strcmp(key, same[i].name))
				kittyset(same[i].is, "%s", v);
		}
	}
}

/* 0 when it cannot be read. */
static int
readkitty(const char *path, int depth)
{
	char *text = NULL, *line, *next, *key, *e, *w, sub[2 * PATH_MAX];
	const char *home = getenv("HOME"), *slash = strrchr(path, '/');
	size_t len = 0, n;
	struct stat st;
	FILE *f;

	if (!(f = fopen(path, "r")))
		return 0;
	/* (no kitty.conf is larger: this is something else) */
	if (fstat(fileno(f), &st) < 0 || !S_ISREG(st.st_mode) || st.st_size > 4 << 20) {
		fclose(f);
		return 0;
	}
	if (kittyfiles < (int)LEN(kittyfile) && realpath(path, kittyfile[kittyfiles]))
		kittyfiles++;
	text = xmalloc(st.st_size + 1);
	while (len < (size_t)st.st_size && (n = fread(text + len, 1, st.st_size - len, f)))
		len += n;
	text[len] = '\0';
	fclose(f);

	for (line = text; *line; line = next) {
		/* a line that begins with \ goes on with the one before */
		for (w = e = line;;) {
			while (*e && *e != '\n')
				*w++ = *e++;
			next = *e ? e + 1 : e;
			e = next + strspn(next, " \t");
			if (*e != '\\')
				break;
			e++;
		}
		while (w > line && isspace((uchar)w[-1]))
			w--;
		*w = '\0';
		key = line + strspn(line, " \t");
		if (!*key || *key == '#')
			continue;
		line = key;
		key = word(&line);
		if (!strcmp(key, "background_image")) {
			/* (from the folder of the file it is named in) */
			if (*line == '/' || *line == '~' || !slash || !strcmp(line, "none"))
				kittyset("background-image", "%s", line);
			else
				kittyset("background-image", "%.*s/%s",
				         (int)(slash - path), path, line);
			continue;
		}
		if (strcmp(key, "include") && strcmp(key, "globinclude")) {
			kittyoption(key, line);
			continue;
		}
		if (depth > 8)
			continue;
		if (*line == '/' || !slash)
			snprintf(sub, sizeof(sub), "%s", line);
		else if (!strncmp(line, "~/", 2) && home)
			snprintf(sub, sizeof(sub), "%s%s", home, line + 1);
		else
			snprintf(sub, sizeof(sub), "%.*s/%s", (int)(slash - path), path, line);
		if (!strcmp(key, "globinclude")) {
#if !defined(__ANDROID__) || __ANDROID_API__ >= 28 /* (no glob before) */
			glob_t g;
			size_t i;

			if (!glob(sub, 0, NULL, &g)) {
				for (i = 0; i < g.gl_pathc; i++)
					readkitty(g.gl_pathv[i], depth + 1);
			}
			globfree(&g);
#endif
			continue;
		}
		readkitty(sub, depth + 1);
	}
	free(text);
	return 1;
}

/* "kitty-config = true", or the file. */
static void
loadkitty(char *v, const char *from, int line)
{
	const char *dir = getenv("KITTY_CONFIG_DIRECTORY"), *home = getenv("HOME");
	const char *xdg = getenv("XDG_CONFIG_HOME");
	char path[PATH_MAX], *def, *at;

	if (!strcmp(v, "false") || !strcmp(v, "no") || !strcmp(v, "off"))
		return;
	if (*v == '/')
		snprintf(path, sizeof(path), "%s", v);
	else if (!strncmp(v, "~/", 2))
		snprintf(path, sizeof(path), "%s%s", home ? home : "", v + 1);
	else if (strcmp(v, "true") && strcmp(v, "yes") && strcmp(v, "on")) {
		badline(from, line, "kitty-config is true, false or the whole path of the file");
		return;
	} else if (dir && *dir)
		snprintf(path, sizeof(path), "%s/kitty.conf", dir);
	else if (xdg && *xdg)
		snprintf(path, sizeof(path), "%s/kitty/kitty.conf", xdg);
	else
		snprintf(path, sizeof(path), "%s/.config/kitty/kitty.conf", home ? home : "");
	memset(&kitty, 0, sizeof(kitty));
	strcpy(kitty.mod, "ctrl+shift");
	if (!readkitty(path, 0)) {
		badline(from, line, "%.90s cannot be read", path);
		return;
	}
	if (kitty.font[0] || kitty.size > 0) {
		def = xstrdup(settings[0].def.s);
		/* (the part before what is said about it) */
		for (at = def; *at && *at != ':'; at += *at == '\\' && at[1] ? 2 : 1)
			;
		*at = '\0';
		kittyset("font", "%s:size=%g", kitty.font[0] ? kitty.font : def,
		         kitty.size > 0 ? kitty.size : 11);
		free(def);
	}
	if (cursorshape == 6 && kitty.beam > 0)
		kittyset("cursor-thickness", "%d", MAX(ptpx(kitty.beam), 1));
	else if (cursorshape == 4 && kitty.underline > 0)
		kittyset("cursor-thickness", "%d", MAX(ptpx(kitty.underline), 1));
}
