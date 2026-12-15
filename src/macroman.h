#ifndef PW_MACROMAN_H
#define PW_MACROMAN_H

#include <glib.h>

/* The first 128 bytes are ASCII. For the rest, use the same mapping as
 * Python's mac_roman codec. Some system converters reject the name MacRoman.
 * Others read 0xC6 and 0xF0 differently even when they accept an alias. */
static const gunichar pw_macroman_high[] = {
    0x00c4, 0x00c5, 0x00c7, 0x00c9, 0x00d1, 0x00d6, 0x00dc, 0x00e1,
    0x00e0, 0x00e2, 0x00e4, 0x00e3, 0x00e5, 0x00e7, 0x00e9, 0x00e8,
    0x00ea, 0x00eb, 0x00ed, 0x00ec, 0x00ee, 0x00ef, 0x00f1, 0x00f3,
    0x00f2, 0x00f4, 0x00f6, 0x00f5, 0x00fa, 0x00f9, 0x00fb, 0x00fc,
    0x2020, 0x00b0, 0x00a2, 0x00a3, 0x00a7, 0x2022, 0x00b6, 0x00df,
    0x00ae, 0x00a9, 0x2122, 0x00b4, 0x00a8, 0x2260, 0x00c6, 0x00d8,
    0x221e, 0x00b1, 0x2264, 0x2265, 0x00a5, 0x00b5, 0x2202, 0x2211,
    0x220f, 0x03c0, 0x222b, 0x00aa, 0x00ba, 0x03a9, 0x00e6, 0x00f8,
    0x00bf, 0x00a1, 0x00ac, 0x221a, 0x0192, 0x2248, 0x2206, 0x00ab,
    0x00bb, 0x2026, 0x00a0, 0x00c0, 0x00c3, 0x00d5, 0x0152, 0x0153,
    0x2013, 0x2014, 0x201c, 0x201d, 0x2018, 0x2019, 0x00f7, 0x25ca,
    0x00ff, 0x0178, 0x2044, 0x20ac, 0x2039, 0x203a, 0xfb01, 0xfb02,
    0x2021, 0x00b7, 0x201a, 0x201e, 0x2030, 0x00c2, 0x00ca, 0x00c1,
    0x00cb, 0x00c8, 0x00cd, 0x00ce, 0x00cf, 0x00cc, 0x00d3, 0x00d4,
    0xf8ff, 0x00d2, 0x00da, 0x00db, 0x00d9, 0x0131, 0x02c6, 0x02dc,
    0x00af, 0x02d8, 0x02d9, 0x02da, 0x00b8, 0x02dd, 0x02db, 0x02c7
};

/* Open, the preview and Import must interpret the same bytes. Keep the
 * system converter for every other choice, including names entered by hand. */
static inline gchar *
pw_convert_text(const gchar *input, gsize length, const gchar *to, const gchar *from,
                gsize *written, GError **error)
{
    const gboolean reading = !g_ascii_strcasecmp(from, "MacRoman") && !g_ascii_strcasecmp(to, "UTF-8");
    const gboolean writing = !g_ascii_strcasecmp(to, "MacRoman") && !g_ascii_strcasecmp(from, "UTF-8");
    if (!reading && !writing)
        return g_convert(input, length, to, from, NULL, written, error);

    GString *result = g_string_sized_new(length);
    if (reading) {
        for (gsize i = 0; i < length; ++i) {
            const guchar byte = (guchar)input[i];
            g_string_append_unichar(result, byte < 128 ? byte : pw_macroman_high[byte - 128]);
        }
    } else {
        const gchar *end = input + length;
        for (const gchar *p = input; p < end; p = g_utf8_next_char(p)) {
            const gunichar character = g_utf8_get_char_validated(p, end - p);
            if (character < 128) {
                g_string_append_c(result, (gchar)character);
                continue;
            }
            if (character == (gunichar)-1 || character == (gunichar)-2) {
                g_set_error_literal(error, G_CONVERT_ERROR, G_CONVERT_ERROR_ILLEGAL_SEQUENCE,
                                    "The text contains invalid UTF-8 or a NUL character.");
                g_string_free(result, TRUE);
                return NULL;
            }
            gsize index = 0;
            while (index < G_N_ELEMENTS(pw_macroman_high) && pw_macroman_high[index] != character)
                ++index;
            if (index == G_N_ELEMENTS(pw_macroman_high)) {
                g_set_error(error, G_CONVERT_ERROR, G_CONVERT_ERROR_ILLEGAL_SEQUENCE,
                            "Choose UTF-8 to keep the character “%.*s” (U+%04X).",
                            (int)(g_utf8_next_char(p) - p), p, character);
                g_string_free(result, TRUE);
                return NULL;
            }
            g_string_append_c(result, (gchar)(index + 128));
        }
    }
    *written = result->len;
    return g_string_free(result, FALSE);
}

#endif
