#include "window.h"

/* Flags range from -955 to 211. A surplus needs at least two digits. */
void counter(char out[8], int value) {
    int n = 0;
    if (value < 0) {
        value = -value;
        out[n++] = (char)0xe2;
        out[n++] = (char)0x88;
        out[n++] = (char)0x92;
    }
    if (!n || value >= 100) out[n++] = (char)('0'+value/100);
    out[n++] = (char)('0'+value/10%10);
    out[n++] = (char)('0'+value%10);
    out[n] = 0;
}
