#ifdef __ANDROID__
/* forward exit notification text to gameactivity. */
void bye_notice_show(const char *text) { (void)kb_call_text_method("showByeNotice", text); }
#else
void bye_notice_show(const char *text) { (void)text; }
#endif
