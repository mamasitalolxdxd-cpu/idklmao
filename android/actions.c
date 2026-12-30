/* The key bar's actions, in C. Included by host.c, so CALL and the lock apply.
 * Each action is a key underterm already understands. */
static const struct { uint32_t sym; unsigned mods; } actions[] = {
	{ 0xff1b, 0 }, { 0xff09, 0 },              /* esc, tab */
	{ 0xff51, 0 }, { 0xff54, 0 }, { 0xff52, 0 }, { 0xff53, 0 }, /* arrows */
	{ 'C', 5 }, { 'V', 5 },                    /* copy, paste */
	{ 'F', 5 },                                /* search */
	{ '-', 4 }, { '=', 4 },                    /* font smaller, larger */
};

static void
jaction(JNIEnv *e, jclass c, jlong h, jint id)
{
	if (id >= 0 && id < (jint)(sizeof(actions) / sizeof(*actions)))
		CALL(ut_key(actions[id].sym, actions[id].mods));
}
