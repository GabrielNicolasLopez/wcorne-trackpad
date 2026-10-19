#pragma once

#include <dt-bindings/zmk/keys.h>

/* Host layout: Spanish (Latin America), Windows 0000080A.
 * These aliases describe characters; ZMK's original names describe US keys.
 */
#define AR_PLUS RBKT
#define AR_MINUS FSLH
#define AR_ASTERISK LS(RBKT)
#define AR_LPAREN LS(N8)
#define AR_RPAREN LS(N9)
#define AR_UNDERSCORE LS(FSLH)
#define AR_EXCL LS(N1)
#define AR_QUESTION LS(MINUS)
#define AR_DQUOTE LS(N2)
#define AR_QUOTE MINUS
#define AR_PIPE GRAVE
#define AR_BACKSLASH RA(MINUS)
#define AR_AT RA(Q)
#define AR_SLASH LS(N7)
#define AR_ENYE SEMI
#define AR_ACUTE LBKT
#define AR_LESS NUBS
#define AR_GREATER LS(NUBS)
#define AR_EQUAL LS(N0)
