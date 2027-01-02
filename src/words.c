/* Texts in other languages: data/words.bin, which tools/words.py makes from the player's own disc and from languages/. A text is looked
   up by its English wording, just before it is drawn or put together with others, so the game itself stays the same in every language.
   The file: 'MKDW', how many languages, then for each its number, how many texts and where they begin; there the marks of the English
   texts (FNV, 64 bits, in order), the places of the translations, and the translations themselves, in the discs' own letters (Windows 1252). */
#include "host_data.h"
#include "datafile.h"
#include "words.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Table { const uint64_t* marks; const uint32_t* places; int count; } Table;
typedef struct Made { struct Made* next; uint64_t mark; int language; char text[]; } Made;      /* with a number put in */
static unsigned char* file;
static size_t file_size;
static Table tables[LANGUAGES];
static Made* made[256];
static int made_count;

static uint64_t mark_of(const char* s, size_t n) { uint64_t h = 14695981039346656037ull; for (size_t i = 0; i < n; i++) h = (h ^ (unsigned char)s[i]) * 1099511628211ull; return h; }

static void load(void) {
    static int tried;
    if (tried) return;
    tried = 1;
    file = data_load("data/words.bin", &file_size);
    const uint32_t* head = (const uint32_t*)file;
    if (file == 0 || file_size < 8 || memcmp(file, "MKDW", 4) || head[1] > 16 || file_size < 8 + head[1] * 12 || file[file_size - 1]) { free(file); file = 0; return; }       /* it ends with the last text's 0 */
    for (uint32_t i = 0; i < head[1]; i++) {
        uint32_t n = head[2 + 3 * i], count = head[3 + 3 * i], at = head[4 + 3 * i]; int sound = n < LANGUAGES && at % 8 == 0 && at < file_size && count <= (file_size - at) / 12;
        for (uint32_t k = 0; sound && k < count; k++) sound = ((const uint32_t*)(file + at + 8 * count))[k] < file_size;
        if (sound) tables[n] = (Table){(const uint64_t*)(file + at), (const uint32_t*)(file + at + 8 * count), (int)count};
    }
}
int words_there(int language) { load(); return language == ENGLISH || (language > 0 && language < LANGUAGES && tables[language].count > 0); }
int words_known(const char* text) { return file != 0 && (const unsigned char*)text >= file && (const unsigned char*)text < file + file_size; }

static const char* find(int language, uint64_t mark) {
    const Table* t = &tables[language]; int a = 0, b = t->count;
    while (a < b) { int m = (a + b) / 2; if (t->marks[m] < mark) a = m + 1; else b = m; }
    return a < t->count && t->marks[a] == mark ? (const char*)file + t->places[a] : 0;
}

static Made* keep_room(int language, uint64_t mark, size_t room) {
    Made* m = made_count > 20000 ? 0 : malloc(sizeof *m + room);
    if (m) { m->mark = mark; m->language = language; m->next = made[mark % 256]; made[mark % 256] = m; made_count++; }
    return m;
}
static const char* kept(int language, uint64_t mark) { for (Made* m = made[mark % 256]; m; m = m->next) if (m->mark == mark && m->language == language) return m->text; return 0; }
static const char* keep(int language, uint64_t mark, const char* text, const char* does) {
    Made* m = keep_room(language, mark, strlen(does) + 4);
    if (m == 0) return text;
    memcpy(m->text, text, 3); strcpy(m->text + 3, does); return m->text;
}

/* "10 KOINS" is looked up as "# KOINS", and gets its numbers back in their order. */
static const char* with_numbers(int language, const char* text, size_t n, uint64_t mark) {
    enum { LONG = 400, NUMBERS = 8 };
    char plain[LONG]; const char* number[NUMBERS]; int digits[NUMBERS], numbers = 0; size_t k = 0;
    if (n >= LONG) return 0;
    for (size_t i = 0; i < n;) {
        if (text[i] < '0' || text[i] > '9') { plain[k++] = text[i++]; continue; }
        if (numbers == NUMBERS) return 0;
        number[numbers] = text + i; digits[numbers] = 0;
        while (i < n && text[i] >= '0' && text[i] <= '9') { i++; digits[numbers]++; }
        numbers++; plain[k++] = '#';
    }
    if (numbers == 0) return 0;
    const char* to = find(language, mark_of(plain, k));
    if (to == 0) return 0;
    size_t room = strlen(to) + n + 1, at = 0; int next = 0;
    Made* m = keep_room(language, mark, room);
    if (m == 0) return 0;
    for (; *to; to++) {
        if (*to != '#' || next == numbers) { m->text[at++] = *to; continue; }
        memcpy(m->text + at, number[next], digits[next]); at += digits[next++];
    }
    m->text[at] = 0;
    return m->text;
}

/* For tests: MKD_WORDS=file lists every text that was looked for and not found. */
static void missed(const char* text, uint64_t mark) {
    static FILE* to; static int asked; static uint64_t seen[4096];
    if (!asked) { const char* name = getenv("MKD_WORDS"); asked = 1; to = name ? fopen(name, "wb") : 0; }
    if (to == 0 || seen[mark % 4096] == mark) return;
    seen[mark % 4096] = mark;
    for (; *text; text++) if (*text == '\n') fputs("\\n", to); else fputc(*text, to);
    fputc('\n', to); fflush(to);
}

const char* words_in(int language, const char* text) {
    if (language <= ENGLISH || language >= LANGUAGES || text == 0 || *text == 0) return text;
    load();
    if (tables[language].count == 0 || words_known(text)) return text;
    size_t n = strlen(text); uint64_t mark = mark_of(text, n);
    const char* to = find(language, mark);
    if (to == 0) to = kept(language, mark);
    if (to == 0) to = with_numbers(language, text, n, mark);
    if (to == 0 && n > 3 && n < 200 && text[1] == ' ' && text[2] == ' ' && strchr("<][|}{+=", text[0])) {        /* a button, and what it does */
        const char* does = words_in(language, text + 3);
        return does == text + 3 ? text : keep(language, mark, text, does);
    }
    if (to == 0) missed(text, mark);
    return to ? to : text;
}
