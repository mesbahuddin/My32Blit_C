#include "ff.h"

#if _USE_LFN != 0
/**
 * @brief  Unicode to OEM / OEM to Unicode conversion.
 * @details This is a minimal implementation for ASCII-only LFN support.
 */
WCHAR ff_convert (WCHAR chr, UINT dir) {
    (void)dir;
    return chr; 
}

/**
 * @brief  Convert a character to upper case.
 */
WCHAR ff_wtoupper (WCHAR chr) {
    if (chr >= 'a' && chr <= 'z') {
        return chr - 'a' + 'A';
    }
    return chr;
}
#endif
