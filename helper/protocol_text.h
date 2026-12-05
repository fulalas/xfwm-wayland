#ifndef HELPER_PROTOCOL_TEXT_H
#define HELPER_PROTOCOL_TEXT_H

#define PROTOCOL_STYLE_BEGIN "style-begin"
#define PROTOCOL_SYMBOL "symbol"
#define PROTOCOL_COLOR "color"
#define PROTOCOL_FONT "font"
#define PROTOCOL_STYLE_END "style-end"
#define PROTOCOL_ICON "icon"
#define PROTOCOL_TERMINATE_FLAG "--terminate"
#define PROTOCOL_TERMINATE_YES "yes"

char *protocol_escape(const char *text);
char *protocol_unescape(const char *text);

#endif
