// editor.c
#include <stddef.h>
#include <stdio.h>
#include <stdarg.h>
#include "tulip_helpers.h"
#include "display.h"
#include "keyscan.h"
#include "polyfills.h"

#define EDITOR_COLOR_FG 255
#define EDITOR_COLOR_COMMENT 229
#define EDITOR_COLOR_STRING 249
#define EDITOR_COLOR_NUMBER 175
#define EDITOR_COLOR_OPERATOR 240
#define EDITOR_COLOR_SELECTION_BG 72
#define EDITOR_COLOR_FUNCTION 188
#define EDITOR_COLOR_BG 36

/* palette from tulip editor v1 with tulip4 pal idxes
255    {248, 248, 242}, //0 foregound, selection FG, class name, code
229    {249, 38, 114},  //1 findscope, comments
249    {230, 220, 109}, //2 monokai sampled string text
175    {175, 125, 250}, //3 monokai sampled number text
240    {253, 151, 31},  //4 deletion indication, operator
72    {73, 72, 62},    //5 selection BG
188    {166, 226, 46},  //6 function name, strings
36    {39, 40, 34},    //7 BG
*/

// shared vars for editor
char ** text_lines;
char * yank;
uint16_t lines = 0; 
uint8_t dirty = 0;
uint16_t *saved_tfb;
uint8_t *saved_tfbf;
tulip_px_t *saved_tfbfg;
tulip_px_t *saved_tfbbg;
uint16_t saved_tfb_y;
uint16_t saved_tfb_x;
uint8_t quit_flag = 0;
uint16_t y_offset = 0;
// Visual rows of the line at y_offset that are scrolled off the top. Zero
// except when a single line is taller than the panel, which only a very long
// line can be now that lines wrap.
static uint16_t y_sub = 0;
uint16_t cursor_x = 0;
// Where the cursor is drawn: a screen row and a screen column. Neither is
// derivable from cursor_x and cursor_y any more -- a line takes as many rows as
// it needs, so the layout in vrows[] is what says where a byte of it lands.
static uint16_t cursor_row = 0;
uint16_t cursor_col = 0;
// The cursor's line, as an offset from the line at the top of the panel. This is
// what every caller of move_cursor() has always passed and still passes; it is a
// file line, not a screen row.
uint16_t cursor_y = 0;
// Set while the editor owns the console's cells. tulip.ime() asks this to work
// out whose cursor to recolour -- the console's own is somewhere else entirely
// while the editor is up, and painting it there would leave a stray block.
uint8_t editor_on_screen = 0;
// The colour of the cell the cursor is standing on. The cursor takes the cell's
// foreground colour over while the IME is on, and this is how the syntax
// highlighting gets it back when the cursor moves off.
static tulip_px_t cursor_fg_under = 0;   // a TFBfg pixel; set from PX(EDITOR_COLOR_FG) when the editor comes up
#define EDITOR_NORMAL 0
#define EDITOR_PROMPT_CHAR 1
#define EDITOR_PROMPT_SEARCH 2
#define EDITOR_PROMPT_SAVE 3
#define EDITOR_PROMPT_READ 3
#define MAX_STRING_LEN 50 // for search string, filenames
#define EDITOR_TAB_SPACES 4
#define V_SCROLL_MARGIN 6

// The editor lays out against the console the panel is actually showing, not
// the largest one the buffer could hold. TFB_ROWS/TFB_COLS size the buffer for
// the smallest TFB font, but tfb_font selects a bigger one at runtime -- the
// Tab5 boots on 12x16, so 45 rows and 106 columns of its 60x160 buffer are on
// screen. Laying out against the buffer put the status bar and, worse, the
// scroll-down trigger fifteen rows below the bottom of the panel: the cursor
// walked off the last visible line and nothing scrolled until it had gone a
// third of a screen further. display.c and modtulip.c already ask for the
// visible geometry; this was the last place that did not.
//
// Buffer strides and allocations stay on TFB_ROWS/TFB_COLS -- only layout
// moves here.
#define EDITOR_ROWS (display_tfb_visible_rows())
#define EDITOR_COLS (display_tfb_visible_cols())
#define EDITOR_STATUS_ROW ((int16_t)EDITOR_ROWS - 1)

// A line wider than the panel wraps onto the next row rather than running off
// the edge, and a column at each side of the text says so: the right gutter
// marks a row the line carries on past, the left gutter marks a row that carries
// one on. They are return arrows, drawn by display_tfb_update() from the cell's
// own geometry rather than taken from a font -- see TFB_WRAP_OUT in display.h
// for why no face could supply them -- and coloured so they do not read as code.
#define EDITOR_COLOR_WRAP EDITOR_COLOR_OPERATOR
#define EDITOR_TEXT_COL 1

char prompted_string[MAX_STRING_LEN];
char current_prompt[MAX_STRING_LEN];
uint8_t prompted_count = 0;
uint8_t editor_mode = EDITOR_NORMAL;
char fn[MAX_STRING_LEN]; 
int mc=0;
int fc=0;

void dbg(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
}


void * editor_malloc(uint32_t size) {
    mc++;
	return malloc_caps(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}


void editor_free(void* ptr) {
    fc++;
    free_caps(ptr);
}


// cursor_x is a byte offset into the line, because that is what every insert,
// delete and line split in this file works in. Once a line can hold Japanese
// that is no longer the same number as the screen column: a fullwidth character
// is up to three bytes and two cells. These four convert between the two, all of
// them going through display_tfb_char_cells() so the editor and the console can
// never disagree about how wide a character is.

// Columns spanned by the bytes [from, to) of line s.
static uint16_t ed_col_between(const char *s, uint16_t from, uint16_t to) {
    uint16_t col = 0, at = from;
    while(s[at] && at < to) {
        uint8_t n = 0;
        uint16_t cp = 0;
        col += display_tfb_char_cells(s + at, &n, &cp);
        at += n ? n : 1;
    }
    return col;
}

// Byte index of the character start at or after byte index `bytes`. Snapping to a
// boundary matters after a vertical move, which carries a byte offset from a line
// that may have split its characters up differently.
static uint16_t ed_snap_byte(const char *s, uint16_t bytes) {
    uint16_t at = 0;
    uint16_t len = strlen(s);
    if(bytes >= len) return len;
    while(at < len) {
        uint8_t n = 0;
        uint16_t cp = 0;
        display_tfb_char_cells(s + at, &n, &cp);
        if(n == 0) n = 1;
        if(at + n > bytes) return at;
        at += n;
    }
    return len;
}

// Byte index one character forward / back from `bytes`.
static uint16_t ed_next_byte(const char *s, uint16_t bytes) {
    uint16_t len = strlen(s);
    if(bytes >= len) return len;
    uint8_t n = 0;
    uint16_t cp = 0;
    display_tfb_char_cells(s + bytes, &n, &cp);
    if(n == 0) n = 1;
    return (bytes + n > len) ? len : bytes + n;
}

static uint16_t ed_prev_byte(const char *s, uint16_t bytes) {
    if(bytes == 0) return 0;
    uint16_t at = 0, prev = 0;
    while(at < bytes) {
        prev = at;
        uint8_t n = 0;
        uint16_t cp = 0;
        display_tfb_char_cells(s + at, &n, &cp);
        at += n ? n : 1;
    }
    return prev;
}

// ---------------------------------------------------------------------------
// Wrapping
//
// A file line is stored whole and drawn across as many screen rows as it needs.
// Nothing here scrolls sideways; instead the rows the panel is showing are
// worked out into vrows[] from (y_offset, y_sub) and everything else -- the
// painter, the cursor, the arrow keys, the page keys -- reads that table. It is
// rebuilt whenever the text or the view moves, which is cheap: it walks at most
// a panel's worth of characters.

typedef struct {
    uint16_t line;      // index into text_lines
    uint16_t start;     // first byte of the line shown on this row
    uint16_t end;       // one past the last
    uint8_t cont_in;    // this row continues the row above
    uint8_t cont_out;   // the line carries on past this row
} ed_vrow_t;

static ed_vrow_t vrows[TFB_ROWS];
static uint16_t vrow_count = 0;

// Columns of text between the two gutters.
static uint16_t ed_wrap_width(void) {
    uint16_t cols = EDITOR_COLS;
    return (cols > 4) ? (uint16_t)(cols - 2) : 2;
}

// One past the last byte of the visual row that starts at `start`. Breaking by
// columns rather than bytes is what keeps a fullwidth character off the seam:
// it moves to the next row whole rather than being cut in half by it.
static uint16_t ed_row_end(const char *s, uint16_t start, uint16_t w) {
    uint16_t at = start, col = 0;
    while(s[at]) {
        uint8_t n = 0;
        uint16_t cp = 0;
        uint8_t cells = display_tfb_char_cells(s + at, &n, &cp);
        if(n == 0) n = 1;
        if(col + cells > w) break;
        col += cells;
        at += n;
    }
    // A character too wide for a whole row would otherwise wrap into an endless
    // run of empty ones. Only reachable on a panel a couple of columns wide, but
    // an editor that hangs is worse than one that overflows a cell.
    if(at == start && s[at]) {
        uint8_t n = 0;
        uint16_t cp = 0;
        display_tfb_char_cells(s + at, &n, &cp);
        at += n ? n : 1;
    }
    return at;
}

// Screen rows a line takes: always at least one, so an empty line still has a
// row to put the cursor on.
static uint16_t ed_wrap_rows(const char *s) {
    const uint16_t w = ed_wrap_width();
    uint16_t at = 0, rows = 0;
    do {
        at = ed_row_end(s, at, w);
        rows++;
    } while(s[at]);
    return rows;
}

// First byte of visual row `sub`, clamped to the last row the line has.
static uint16_t ed_row_start(const char *s, uint16_t sub) {
    const uint16_t w = ed_wrap_width();
    uint16_t at = 0;
    for(uint16_t i=0;i<sub;i++) {
        uint16_t next = ed_row_end(s, at, w);
        if(!s[next]) return at;
        at = next;
    }
    return at;
}

// Which visual row byte `bx` sits on, and where that row starts. A byte on a
// wrap point belongs to the row it opens rather than the one it closes, which is
// what puts the cursor at the head of the next row when you walk onto the seam.
// The end of the line is the exception: there is no row below to put it on.
static uint16_t ed_sub_of_byte(const char *s, uint16_t bx, uint16_t *row_start) {
    const uint16_t w = ed_wrap_width();
    uint16_t at = 0, sub = 0;
    while(1) {
        uint16_t next = ed_row_end(s, at, w);
        if(bx < next || !s[next]) break;
        at = next;
        sub++;
    }
    if(row_start) *row_start = at;
    return sub;
}

// The byte at column `col` of the row [start, end), or the row's end if the row
// stops short of it. Landing inside a fullwidth character gives its first byte.
static uint16_t ed_byte_at_col(const char *s, uint16_t start, uint16_t end, uint16_t col) {
    uint16_t at = start, c = 0;
    while(at < end && s[at]) {
        uint8_t n = 0;
        uint16_t cp = 0;
        uint8_t cells = display_tfb_char_cells(s + at, &n, &cp);
        if(c + cells > col) break;
        c += cells;
        at += n ? n : 1;
    }
    return at;
}

// Lay the panel out from (y_offset, y_sub).
static void ed_build_vrows(void) {
    const uint16_t max_rows = (EDITOR_STATUS_ROW > 0) ? (uint16_t)EDITOR_STATUS_ROW : 1;
    const uint16_t w = ed_wrap_width();
    vrow_count = 0;
    for(uint16_t l = y_offset; l < lines && vrow_count < max_rows; l++) {
        const char *s = text_lines[l];
        uint16_t at = 0, sub = 0;
        while(1) {
            uint16_t end = ed_row_end(s, at, w);
            uint8_t more = s[end] ? 1 : 0;
            // The rows of the top line that have been scrolled past are walked
            // but not emitted.
            if(!(l == y_offset && sub < y_sub)) {
                if(vrow_count >= max_rows) break;
                vrows[vrow_count].line = l;
                vrows[vrow_count].start = at;
                vrows[vrow_count].end = end;
                vrows[vrow_count].cont_in = (sub > 0);
                vrows[vrow_count].cont_out = more;
                vrow_count++;
            }
            if(!more) break;
            at = end;
            sub++;
        }
    }
}

// The screen row byte `bx` of line `line` is on, or -1 if it is not on the panel.
static int16_t ed_row_of_byte(uint16_t line, uint16_t bx) {
    for(uint16_t r=0;r<vrow_count;r++) {
        if(vrows[r].line != line) continue;
        // A byte before the first row shown of this line is above the panel.
        if(bx < vrows[r].start) return -1;
        if(bx < vrows[r].end) return (int16_t)r;
        if(!vrows[r].cont_out) return (int16_t)r;
    }
    return -1;
}

// The first screen row a line occupies, or -1 if none of it is on the panel.
static int16_t ed_first_row_of_line(uint16_t line) {
    for(uint16_t r=0;r<vrow_count;r++) if(vrows[r].line == line) return (int16_t)r;
    return -1;
}

// Put (line, sub) about half a panel down from the top -- the same place the
// editor has always landed the cursor when it scrolled. Walking back by visual
// rows rather than by file lines is what keeps that honest when the lines above
// wrap.
static void ed_scroll_to(uint16_t line, uint16_t sub) {
    const uint16_t want = (uint16_t)EDITOR_STATUS_ROW / 2;
    uint16_t l = line, sb = sub, n = 0;
    while(n < want) {
        if(sb > 0) {
            sb--;
        } else if(l > 0) {
            l--;
            sb = ed_wrap_rows(text_lines[l]) - 1;
        } else {
            break;
        }
        n++;
    }
    y_offset = l;
    y_sub = sb;
}

// Make sure byte `bx` of `line` is on the panel, scrolling if it is not.
// Returns 1 when the view moved, i.e. when everything has to be repainted.
static uint8_t ed_ensure_visible(uint16_t line, uint16_t bx) {
    ed_build_vrows();
    if(ed_row_of_byte(line, bx) >= 0) return 0;
    uint16_t sub = ed_sub_of_byte(text_lines[line], bx, NULL);
    ed_scroll_to(line, sub);
    ed_build_vrows();
    if(ed_row_of_byte(line, bx) < 0) {
        // A single line taller than the whole panel: start the view inside it.
        y_offset = line;
        y_sub = sub;
        ed_build_vrows();
    }
    return 1;
}


// Colour a character's cells. A fullwidth one is two, and colouring only the
// left half leaves the right half in whatever colour the previous line left it.
// `col` is signed because a character scrolled off to the left lands at a
// negative column, and the whole of it is then outside the window.
static void ed_paint_fg(uint16_t y, int32_t col, uint8_t cells, uint8_t color) {
    tulip_px_t px = PX(color);
    for(uint8_t c=0;c<cells;c++) {
        if(col + c >= 0 && col + c < TFB_COLS) TFBfg[y*TFB_COLS+col+c] = px;
    }
}

// Colour one visual row. The state machine runs from the start of the line and
// not from the start of the row, because a string or a comment that opened on an
// earlier row has to keep its colour across the wrap; only the bytes in
// [start, end) paint, and the rest arrive at ed_paint_fg() with a negative
// column, which is where they are dropped.
static void ed_highlight(uint16_t y, const char *line, uint16_t start, uint16_t end) {
    // {"False", "None", "True", "and", "as", "assert", "break", "class", "continue", "def", 
    //  "del", "elif", "else", "except", "finally", "for", "from", "global", "if", "import", "in", "is", "lambda", "nonlocal", 
    //  "not", "or", "pass", "raise", "return", "try", "while", "with", "yield"};
    const char operators[]= ":;-/=+-()[]{}\'\".,\\|!@#$%^&*<>?"; // this + space is delims

    uint8_t state = 0;
    // Both lengths out of the loop: they were called per character, and the
    // walk over the rows above makes that quadratic in the length of the line.
    const uint16_t line_len = strlen(line);
    const uint8_t operator_count = strlen(operators);
    // Column within this row, counted only once we are inside it.
    uint16_t col = 0;
    // TODO: keywords, function calls a = dog(), etc, kwargs?
    for(uint16_t i=0;i<line_len;) {
        uint8_t operator_hit = 0;
        char c = line[i];
        uint8_t char_bytes = 0;
        uint16_t char_cp = 0;
        uint8_t char_cells = display_tfb_char_cells(line + i, &char_bytes, &char_cp);
        if(char_bytes == 0) char_bytes = 1;
        const int32_t cell = (i >= start) ? (int32_t)(EDITOR_TEXT_COL + col) : -1;
        if(!state) { 
            for(uint8_t j=0;j<operator_count;j++) {
                if(c==operators[j]) {
                    operator_hit = 1;
                }
            }
            if(c==34 || c==39) {
                state = 1;
                ed_paint_fg(y, cell, char_cells, EDITOR_COLOR_STRING);
            } else if (c==39) {
                state = 2;
                ed_paint_fg(y, cell, char_cells, EDITOR_COLOR_STRING);
            } else if(c==35) {
                state = 3;
                ed_paint_fg(y, cell, char_cells, EDITOR_COLOR_COMMENT);
            } else if(c>='0' && c<='9') {
                ed_paint_fg(y, cell, char_cells, EDITOR_COLOR_NUMBER);
            } else if(operator_hit) {
                ed_paint_fg(y, cell, char_cells, EDITOR_COLOR_OPERATOR);
            } else {
                ed_paint_fg(y, cell, char_cells, EDITOR_COLOR_FG);
            }
        } else {
            // We are in a state
            if(state == 1) {
                if(c==34) state = 0;
                ed_paint_fg(y, cell, char_cells, EDITOR_COLOR_STRING);
            } else if(state ==2) {
                if(c==39) state = 0;
                ed_paint_fg(y, cell, char_cells, EDITOR_COLOR_STRING);
            } else if(state == 3) {
                ed_paint_fg(y, cell, char_cells, EDITOR_COLOR_COMMENT);
            } 
        }
        if(i >= start) col += char_cells;
        i += char_bytes;
        if(i >= end) break;
    }
}

void clear_row(uint16_t y) {
	if(y < TFB_ROWS) {
		for(uint16_t i=0;i<TFB_COLS;i++) {
			TFB[y*TFB_COLS+i] = 0;
		}	
	}
}
void format_at_row(uint8_t format, int16_t len, uint16_t y) {
	if(y<TFB_ROWS) {
		if(len <0) len = TFB_COLS;
		for(uint16_t i=0;i<len;i++) {
			TFBf[y*TFB_COLS+i] = format;
			TFBfg[y*TFB_COLS+i] = PX(EDITOR_COLOR_FG);
			TFBbg[y*TFB_COLS+i] = PX(EDITOR_COLOR_BG);
            // Fill in spaces if not given, for screen-wide banners
            if(TFB[y*TFB_COLS+i]==0) TFB[y*TFB_COLS+i] = 32;
		}
	}
}
// Paints a whole string from column 0, with no gutters and no highlighting.
// This is the status bar and its prompts; the file's own lines go through
// ed_paint_vrow().
void string_at_row(char * s, int16_t len, uint16_t y) {
    //dbg("string at row ###%s### len %d y %d\n", s, len, y);
    if(s!=NULL) {
    	if(len < 0) len=strlen(s);
    	if(y<TFB_ROWS) {
            // len is a byte count from every caller (strlen, or a status line's
            // own length), and the cells it fills is a different number once the
            // line holds Japanese. Place characters, then clear from wherever the
            // last one actually ended.
            char saved = 0;
            uint8_t truncated = (len < (int16_t)strlen(s));
            if(truncated) { saved = s[len]; s[len] = 0; }
            uint16_t cells = display_tfb_place_str(s, 0, y);
            if(truncated) s[len] = saved;
    		for(uint16_t i=0;i<cells;i++) {
    			TFBf[y*TFB_COLS+i] = 0; ;
    			TFBfg[y*TFB_COLS+i] = PX(EDITOR_COLOR_FG);
    			TFBbg[y*TFB_COLS+i] = PX(EDITOR_COLOR_BG);
    		}
    		for(uint16_t i=cells;i<TFB_COLS;i++) {
    			TFB[y*TFB_COLS+i] = 0;
    		}
    	}
    }
}


// Paints one visual row: the left gutter, the slice of the line it shows, and
// the right gutter. The only place that knows what a wrapped line looks like.
static void ed_paint_vrow(uint16_t y, const ed_vrow_t *v) {
    if(y >= TFB_ROWS || v->line >= lines) return;
    char *s = text_lines[v->line];
    const uint16_t cols = (EDITOR_COLS < TFB_COLS) ? (uint16_t)EDITOR_COLS : (uint16_t)TFB_COLS;
    const uint16_t last = cols - 1;
    // Promote the console before placing anything, for the same reason
    // display_tfb_place_str() does it: the two fonts encode cells differently.
    display_tfb_promote_for_str(s);
    // Attributes across the whole visible row first. A cell the text no longer
    // reaches would otherwise keep whatever colour the last line left on it.
    for(uint16_t i=0;i<cols;i++) {
        TFBf[y*TFB_COLS+i] = 0;
        TFBfg[y*TFB_COLS+i] = PX(EDITOR_COLOR_FG);
        TFBbg[y*TFB_COLS+i] = PX(EDITOR_COLOR_BG);
    }
    // The left gutter is always written, never left as an empty cell:
    // display_tfb_update() ends a row at its first zero cell, so a blank one here
    // would hide the whole row.
    TFB[y*TFB_COLS] = v->cont_in ? TFB_WRAP_IN : 32;
    // The text, as a byte range. Terminating the line in place is what
    // string_at_row() does for the status bar and for the same reason: every
    // placer below this takes a C string.
    const char saved = s[v->end];
    s[v->end] = 0;
    const uint16_t cells = display_tfb_place_str(s + v->start, EDITOR_TEXT_COL, y);
    s[v->end] = saved;
    uint16_t at = EDITOR_TEXT_COL + cells;
    if(v->cont_out) {
        // Pad out to the right gutter. A row that carries on is full to within a
        // cell -- the only gap is one a fullwidth character would not fit in --
        // but it still has to be a space, for the zero-cell reason above.
        for(uint16_t i=at;i<last;i++) TFB[y*TFB_COLS+i] = 32;
        TFB[y*TFB_COLS+last] = TFB_WRAP_OUT;
        at = last + 1;
    }
    for(uint16_t i=at;i<TFB_COLS;i++) TFB[y*TFB_COLS+i] = 0;
    ed_highlight(y, s, v->start, v->end);
    if(v->cont_in) TFBfg[y*TFB_COLS] = PX(EDITOR_COLOR_WRAP);
    if(v->cont_out) TFBfg[y*TFB_COLS+last] = PX(EDITOR_COLOR_WRAP);
}


// (Re) paints the text area from row start_at_y down, and the layout with it.
void paint_tfb(uint16_t start_at_y) {
    const int16_t status_row = EDITOR_STATUS_ROW;
    ed_build_vrows();
    for(int16_t y=start_at_y;y<status_row;y++) {
        if((uint16_t)y < vrow_count) {
            ed_paint_vrow((uint16_t)y, &vrows[y]);
        } else {
            clear_row(y);
        }
    }
    // The cursor is about to be undone from the cell it was on, by writing back
    // the colour that cell had before the cursor landed on it -- which a repaint
    // has just made stale. Take the fresh one, or the undo leaves a miscoloured
    // cell behind wherever the cursor happened to be standing.
    if(cursor_row >= start_at_y && cursor_row < (uint16_t)status_row && cursor_col < TFB_COLS) {
        cursor_fg_under = TFBfg[cursor_row*TFB_COLS+cursor_col];
    }
    display_tfb_update(-1);
}


// Repaint after the line `line_no` changed in place. `rows_before` is how many
// rows it took before the edit: while that has not changed, nothing below it has
// moved and only its own rows need painting -- which matters, because this is
// the path every keystroke takes and a full repaint is a whole screen of pixels.
static void ed_repaint_line(uint16_t line_no, uint16_t rows_before) {
    ed_build_vrows();
    const int16_t first = ed_first_row_of_line(line_no);
    const uint16_t rows_now = ed_wrap_rows(text_lines[line_no]);
    if(first < 0 || rows_now != rows_before) {
        paint_tfb(first < 0 ? 0 : (uint16_t)first);
        return;
    }
    for(uint16_t r=(uint16_t)first; r<(uint16_t)first+rows_now && r<vrow_count; r++) {
        ed_paint_vrow(r, &vrows[r]);
        if(r == cursor_row && cursor_col < TFB_COLS) cursor_fg_under = TFBfg[r*TFB_COLS+cursor_col];
        display_tfb_update((int8_t)r);
    }
}


// Repaint from the first row of `line_no` down: for an edit that added or
// removed a line, where everything below it has moved.
static void ed_repaint_from_line(uint16_t line_no) {
    ed_build_vrows();
    const int16_t first = ed_first_row_of_line(line_no);
    paint_tfb(first < 0 ? 0 : (uint16_t)first);
}



// Move the cursor to byte x of the file line y rows below the top of the panel,
// scrolling the view if that is not on screen. `y` counts file lines and not
// screen rows -- which is what every caller has always passed -- so a line that
// wraps does not change what any of them has to work out. Where that lands on
// the screen is the layout's business, not theirs.
void move_cursor(int16_t x, int16_t y) {
	// Undo old cursor. Indexed by the screen row and column it was painted at,
	// which is neither cursor_y (a file line) nor cursor_x (a byte offset).
	TFBf[cursor_row*TFB_COLS+cursor_col] = 0; 
	TFBfg[cursor_row*TFB_COLS+cursor_col] = cursor_fg_under;
    display_tfb_update((int8_t)cursor_row);

	const int16_t status_row = EDITOR_STATUS_ROW;
	if(lines == 0) return;

	// The line asked for. Clamped rather than trusted: page down hands this a row
	// past the end of the file on purpose, and search hands it one a long way
	// above the top.
	int32_t line_no = (int32_t)y_offset + y;
	if(line_no < 0) line_no = 0;
	if(line_no > (int32_t)lines - 1) line_no = (int32_t)lines - 1;
	char *s = text_lines[line_no];
	const uint16_t len = strlen(s);
	if(x < 0) x = 0;
	uint16_t bx = ((uint32_t)x > (uint32_t)len) ? len : (uint16_t)x;
	// After a vertical move the byte offset came off a different line, which may
	// have split its characters up differently.
	bx = ed_snap_byte(s, bx);

	if(ed_ensure_visible((uint16_t)line_no, bx)) {
		paint_tfb(0);
	}
	cursor_y = (uint16_t)line_no - y_offset;
	cursor_x = bx;
	int16_t r = ed_row_of_byte((uint16_t)line_no, bx);
	if(r < 0) r = 0;   // cannot happen after ed_ensure_visible(); do not index past the panel if it does
	cursor_row = (uint16_t)r;
	cursor_col = EDITOR_TEXT_COL + ed_col_between(s, vrows[r].start, bx);
	if(cursor_col >= TFB_COLS) cursor_col = TFB_COLS - 1;

	// Put in new cursor 
    TFBf[cursor_row*TFB_COLS+cursor_col] = FORMAT_INVERSE|FORMAT_FLASH;
    // Inverse video paints the block from the foreground colour, so this is what
    // makes the editor's cursor orange while the IME has the keyboard -- the same
    // indicator the console shows, because the editor is just as likely to be
    // where you are typing Japanese.
    cursor_fg_under = TFBfg[cursor_row*TFB_COLS+cursor_col];
    if(ime_active) TFBfg[cursor_row*TFB_COLS+cursor_col] = IME_CURSOR_COLOR;

    if(TFB[cursor_row*TFB_COLS+cursor_col]==0) TFB[cursor_row*TFB_COLS+cursor_col] = 32;

    display_tfb_update((int8_t)cursor_row);

	// Update status bar
	// Room for gcc's worst case of the format below; clamped to TFB_COLS when shown.
	char status[400];
	// TODO, padding better 
	float percent = ((float)(cursor_y+y_offset+1) / (float)lines) * 100.0;
    char dirty_char = ' ';
    if(dirty) dirty_char = '*';
    // The column is the one in the line, not the one on the screen: a wrapped
    // line puts those two a row's width apart.
    const uint16_t line_col = ed_col_between(s, 0, bx);
    #ifdef TDECK
    // Smaller screen, less space for text
	sprintf(status, "%04d / %04d [%02.2f%%] %3d %.10s %c", cursor_y+y_offset+1, lines,  percent, line_col, fn, dirty_char);
    #else
    // Up to 35 characters of the filename, fewer on a narrow screen (the
    // rest of the line takes ~28 columns).
    const int fn_width = (TFB_COLS - 28) < 35 ? (TFB_COLS - 28) : 35;
    snprintf(status, sizeof(status), "%04d / %04d [%02.2f%%] %3d %.*s %c", cursor_y+y_offset+1, lines,  percent, line_col, fn_width, fn, dirty_char);
    #endif    
	size_t status_len = strlen(status);
	if(status_len > TFB_COLS) status_len = TFB_COLS;
	string_at_row(status, status_len, status_row);
	format_at_row(FORMAT_INVERSE, -1, status_row);
    display_tfb_update(status_row);


}

// Recolour the cursor in place, for when the IME is switched on or off while the
// editor is up. Same reason as display_tfb_refresh_cursor(): the colour is
// decided when the cursor is painted, and the editor only paints it when the
// cursor moves.
void editor_refresh_cursor(void) {
    if(!editor_on_screen) return;
    TFBfg[cursor_row*TFB_COLS+cursor_col] = ime_active ? IME_CURSOR_COLOR : cursor_fg_under;
    display_tfb_update((int8_t)cursor_row);
}

// Both page keys move the view by visual rows, so a screenful is a screenful
// however much of it is taken up by wrapped lines, and then put the cursor on
// the row that is now at the top.
void editor_page_up() {
	uint16_t n = (EDITOR_ROWS > V_SCROLL_MARGIN) ? (uint16_t)(EDITOR_ROWS - V_SCROLL_MARGIN) : 1;
	uint16_t l = y_offset, sb = y_sub;
	for(uint16_t i=0;i<n;i++) {
		if(sb > 0) {
			sb--;
		} else if(l > 0) {
			l--;
			sb = ed_wrap_rows(text_lines[l]) - 1;
		} else {
			break;
		}
	}
	y_offset = l;
	y_sub = sb;
	paint_tfb(0);
	// The top row is not always the first row of the line at y_offset -- y_sub
	// can start the view part way into a line taller than the panel -- so the
	// line is taken from the row rather than assumed to be y_offset.
	if(vrow_count) move_cursor(vrows[0].start, (int16_t)vrows[0].line - (int16_t)y_offset);
}

void editor_page_down() {
	uint16_t n = (EDITOR_ROWS > V_SCROLL_MARGIN) ? (uint16_t)(EDITOR_ROWS - V_SCROLL_MARGIN) : 1;
	uint16_t l = y_offset, sb = y_sub;
	for(uint16_t i=0;i<n;i++) {
		uint16_t rows = ed_wrap_rows(text_lines[l]);
		if(sb + 1 < rows) {
			sb++;
		} else if(l + 1 < lines) {
			l++;
			sb = 0;
		} else {
			break;
		}
	}
	y_offset = l;
	y_sub = sb;
	paint_tfb(0);
	// The top row is not always the first row of the line at y_offset -- y_sub
	// can start the view part way into a line taller than the panel -- so the
	// line is taken from the row rather than assumed to be y_offset.
	if(vrow_count) move_cursor(vrows[0].start, (int16_t)vrows[0].line - (int16_t)y_offset);
}

void save_tfb() {
	// Already holding the REPL's screen: a second save would overwrite it
	// with the editor's and leak the first set of buffers.
	if(saved_tfb != NULL) return;
	// A codepoint per cell, not a byte: saving it into a uint8_t buffer would
	// truncate every Japanese character on screen to its low byte.
	saved_tfb = (uint16_t*)editor_malloc(TFB_ROWS*TFB_COLS*sizeof(uint16_t));
	saved_tfbf= (uint8_t*)editor_malloc(TFB_ROWS*TFB_COLS);
	saved_tfbfg= (tulip_px_t*)editor_malloc(TFB_ROWS*TFB_COLS*sizeof(tulip_px_t));
	saved_tfbbg= (tulip_px_t*)editor_malloc(TFB_ROWS*TFB_COLS*sizeof(tulip_px_t));
	for(uint16_t y=0;y<TFB_ROWS*TFB_COLS;y++) {
		saved_tfb[y] = TFB[y];
		saved_tfbf[y]= TFBf[y];
		saved_tfbfg[y]= TFBfg[y];
		saved_tfbbg[y]= TFBbg[y];
		TFB[y] = 0;
		TFBf[y] = 0;
		TFBfg[y] = PX(EDITOR_COLOR_FG);
		TFBbg[y] = PX(EDITOR_COLOR_BG);
	}
	editor_on_screen = 1;
	cursor_fg_under = PX(EDITOR_COLOR_FG);
	saved_tfb_y = tfb_y_row;
	saved_tfb_x = tfb_x_col;
	tfb_y_row = 0;
	tfb_x_col = 0;
    for(uint16_t y=0;y<V_RES+OFFSCREEN_Y_PX;y++) {
        for(uint16_t x=0;x<H_RES+OFFSCREEN_X_PX;x++) {
            display_set_bg_pixel_pal(x,y,EDITOR_COLOR_BG);
        }
    }
}

void restore_tfb() {
	// Nothing saved -- restored already. Quitting an editor that was switched
	// away from deactivates it a second time, and freeing the buffers again
	// aborted in the heap.
	if(saved_tfb == NULL) return;
	editor_on_screen = 0;
	for(uint16_t y=0;y<TFB_ROWS*TFB_COLS;y++) {
		TFB[y] = saved_tfb[y];
		TFBf[y] = saved_tfbf[y];
		TFBfg[y] = saved_tfbfg[y];
		TFBbg[y] = saved_tfbbg[y];
        //if(y%TFB_COLS==0) delay_ms(1);
	}
	editor_free(saved_tfb);
	editor_free(saved_tfbf);
	editor_free(saved_tfbfg);
	editor_free(saved_tfbbg);
	saved_tfb = NULL;
	saved_tfbf = NULL;
	saved_tfbfg = NULL;
	saved_tfbbg = NULL;
	tfb_y_row = saved_tfb_y;
	tfb_x_col = saved_tfb_x;
    for(uint16_t y=0;y<V_RES+OFFSCREEN_Y_PX;y++) {
        for(uint16_t x=0;x<H_RES+OFFSCREEN_X_PX;x++) {
            display_set_bg_pixel_pal(x,y,bg_pal_color);
        }
    }
    display_tfb_update(-1);
}

void editor_new_file() {
    text_lines = (char**)editor_malloc(sizeof(char**)*1);
    text_lines[0] = (char*)editor_malloc(sizeof(char)*1);
    text_lines[0][0]=0;
    lines=1;
}


void editor_open_file(const char *filename) {
    // A file may already be loaded, if so, insert the lines where we are
	uint16_t c = 0;
    uint16_t new_lines = 0;
	//dbg("opening file %s\n", filename);
	int32_t fs = file_size(filename);
	if(fs > 0) {
		char * text = (char*) editor_malloc(fs+3); 
		uint32_t bytes_read = read_file(filename, (uint8_t*)text, fs, 0);
        //dbg("Filesize %d bytes read %d\n", fs, bytes_read);
        new_lines = 1;
        //if(text[bytes_read-1]!='\n') { new_lines = 0; dbg("adding n\n"); text[bytes_read] = '\n'; bytes_read++; }
		text[bytes_read] = 0; // end

		// Promote the console to the Japanese face here, on the whole file,
		// rather than leaving display_tfb_place_str() to do it at the first row
		// that needs it. The two fonts can differ in geometry, and EDITOR_ROWS
		// and EDITOR_COLS read that geometry: a promotion partway through
		// paint_tfb() would re-lay the screen under a paint that had already
		// placed its status row somewhere else.
		display_tfb_promote_for_str(text);

		// #580: expand tab characters to spaces so files saved with tabs (e.g.
		// from the web editors) are editable here. The editor stores indentation
		// as spaces (Tab inserts EDITOR_TAB_SPACES spaces), so a literal tab
		// would otherwise show as a single un-editable character.
		uint32_t tab_count = 0;
		for(uint32_t i=0;i<bytes_read;i++) if(text[i]=='\t') tab_count++;
		if(tab_count) {
			uint32_t expanded_len = bytes_read + tab_count*(EDITOR_TAB_SPACES-1);
			char * expanded = (char*) editor_malloc(expanded_len+3);
			uint32_t j = 0;
			for(uint32_t i=0;i<bytes_read;i++) {
				if(text[i]=='\t') {
					for(uint8_t s=0;s<EDITOR_TAB_SPACES;s++) expanded[j++] = ' ';
				} else {
					expanded[j++] = text[i];
				}
			}
			expanded[j] = 0;
			editor_free(text);
			text = expanded;
			bytes_read = j;
		}
		for(uint32_t i=0;i<bytes_read;i++) if(text[i]=='\n') new_lines++;
		//dbg("File %s has %d lines. %d bytes\n", filename, new_lines,bytes_read);
		char ** incoming_text_lines = (char**)editor_malloc(sizeof(char*)*(new_lines));

		uint32_t last = 0;
		for(uint32_t i=0;i<bytes_read+1;i++) {
			if(text[i]=='\n' || i==bytes_read) {
                //dbg("mallocing line %d\n", c);
				incoming_text_lines[c]  = editor_malloc(i-last + 1);
				uint16_t x;
				for(x=0;x<i-last;x++) { 
					incoming_text_lines[c][x] = text[last+x];
				}
				incoming_text_lines[c][x] = 0;
				last = i+1;
				c++;
			}
		}
        if(c < new_lines) {
            //dbg("allocing last line %d\n", c);
            incoming_text_lines[c] = editor_malloc(1);
            incoming_text_lines[c][0] = 0;
        }
		editor_free(text);

		//dbg("File %s read with %d lines. Inserting at position %d. existing lines %d\n", filename, new_lines, y_offset+cursor_y, lines);

        // Now insert the text lines at cursor_y+y_offset
        char ** combined_text_lines = (char**)editor_malloc(sizeof(char*)*(new_lines+lines));
        uint16_t line = 0;
        for(uint16_t y=0;y<cursor_y+y_offset;y++) {
            combined_text_lines[line++] = text_lines[y];
        }
        for(uint16_t y=0;y<new_lines;y++) {
            combined_text_lines[line++] = incoming_text_lines[y];
        }
        for(uint16_t y=cursor_y+y_offset;y<lines;y++) {
            combined_text_lines[line++] = text_lines[y];
        }
        if(lines) { 
            editor_free(text_lines);
        }
        editor_free(incoming_text_lines);
        text_lines = combined_text_lines;
        //dbg("Setting lines to %d, was %d\n", lines+new_lines, lines);
        lines = lines + new_lines;
	} else {
        //dbg("File doesn't exist\n");
        editor_new_file();
    }

	paint_tfb(0);
}

void prompt_for_string(char * prompt,  uint8_t mode) {
    prompted_count = 0;
    prompted_string[0] = 0;
    strcpy(current_prompt, prompt);
    string_at_row(prompt, -1, EDITOR_STATUS_ROW);
    format_at_row(FORMAT_INVERSE, -1, EDITOR_STATUS_ROW);
    paint_tfb(EDITOR_STATUS_ROW);
    display_tfb_update(EDITOR_STATUS_ROW);
    editor_mode=mode;
}


void editor_save() {
    if(strlen(fn)) {
        uint32_t bytes = 0;
        for(uint16_t i=0;i<lines;i++) { if(text_lines[i] != NULL) bytes = bytes + strlen(text_lines[i]) + 1; }
        char * text = (char*)editor_malloc(bytes);
        uint32_t c = 0;
        for(uint16_t i=0;i<lines;i++) { 
            if(text_lines[i]!=NULL) {
                if(text_lines[i][0] != 0) {
                    for(uint16_t j=0;j<strlen(text_lines[i]);j++) {
                        text[c++] = text_lines[i][j];
                    }
                    text[c++] = '\n';
                } else {
                    text[c++] = '\n';
                }
            }
        }
        //display_stop();
        write_file(fn, (uint8_t*)text, c, 0);
        //display_start();
        dirty = 0;
        editor_free(text);
        //dbg("Saved %s\n", fn);
        move_cursor(cursor_x, cursor_y);
    } else {
        dbg("No filename given, not saving\n");
    }
}



void editor_insert_character(int c) {
	dirty = 1;
	char * source_line = text_lines[cursor_y + y_offset];
	// How many rows the line took before the edit. While that does not change,
	// nothing below it moves and the repaint stays on this line's own rows.
	const uint16_t rows_before = ed_wrap_rows(source_line);
	char * dest_line = (char*)editor_malloc(strlen(source_line) + 2);
	for(uint16_t i=0;i<cursor_x;i++) {
		dest_line[i] = source_line[i];
	}
	dest_line[cursor_x] = (uint8_t) c;
	for(uint16_t i=cursor_x+1;i<strlen(source_line)+1;i++) {
		dest_line[i] = source_line[i-1];
	}
	dest_line[strlen(source_line)+1] = 0;
    editor_free(source_line); 
	text_lines[cursor_y + y_offset] = dest_line;
	ed_repaint_line(cursor_y + y_offset, rows_before);
	move_cursor(cursor_x+1, cursor_y);
}

// Insert a whole UTF-8 string at the cursor. editor_insert_character() takes one
// byte and is what the keyboard drives; the IME commits several bytes at once --
// 「日本語」 is nine of them and three characters -- and going through the
// per-byte path would leave the line mid-sequence between calls and repaint it
// three times.
void editor_insert_string(const char *text) {
    if(text == NULL || text[0] == 0) return;
    // This is reachable from Python as tulip.editor_insert(), so it has to be
    // safe when no editor is running rather than trusting the caller.
    if(text_lines == NULL || lines == 0 || (uint16_t)(cursor_y + y_offset) >= lines) return;
    dirty = 1;
    char *source_line = text_lines[cursor_y + y_offset];
    const uint16_t rows_before = ed_wrap_rows(source_line);
    uint16_t source_len = strlen(source_line);
    uint16_t add = strlen(text);
    char *dest_line = (char*)editor_malloc(source_len + add + 1);
    memcpy(dest_line, source_line, cursor_x);
    memcpy(dest_line + cursor_x, text, add);
    memcpy(dest_line + cursor_x + add, source_line + cursor_x, source_len - cursor_x);
    dest_line[source_len + add] = 0;
    editor_free(source_line);
    text_lines[cursor_y + y_offset] = dest_line;
    ed_repaint_line(cursor_y + y_offset, rows_before);
    move_cursor(cursor_x + add, cursor_y);
}

void editor_linestart() {
	move_cursor(0, cursor_y);
}

void editor_lineend() {
	move_cursor(strlen(text_lines[cursor_y + y_offset]), cursor_y);
}

void editor_backspace() {
	dirty = 1;
	char* cur_line = text_lines[cursor_y + y_offset];
	const uint16_t rows_before = ed_wrap_rows(cur_line);
	if(cursor_x > 0) {
        // Check if there's a tab / N spaces before us
        uint8_t no_tab = 1;
        uint16_t space_count = 0;
        if(cursor_x>=EDITOR_TAB_SPACES) {
            no_tab = 0;
            for(int16_t i=cursor_x-1;i>=0;i--) {
                if(cur_line[i] != 32) { no_tab = 1; } else { space_count++; }
            }
        }
        if(!no_tab && (space_count % EDITOR_TAB_SPACES == 0)) {
            // delete N characters
            for(uint16_t i=cursor_x-EDITOR_TAB_SPACES;i<strlen(cur_line);i++) {
                cur_line[i] = cur_line[i + EDITOR_TAB_SPACES];
            }
            ed_repaint_line(cursor_y + y_offset, rows_before);
            move_cursor(cursor_x-EDITOR_TAB_SPACES, cursor_y);
        } else {
            // A whole character, which is up to three bytes of UTF-8. Removing
            // one byte of a Japanese character would leave the rest of it behind
            // as an invalid sequence.
            uint16_t prev = ed_prev_byte(cur_line, cursor_x);
            uint16_t gone = cursor_x - prev;
            uint16_t line_len = strlen(cur_line);
    		for(uint16_t i=prev;i+gone<=line_len;i++) {
	       		cur_line[i] = cur_line[i + gone];
    		}
            ed_repaint_line(cursor_y + y_offset, rows_before);
            move_cursor(prev, cursor_y);
        }
	} else {
		// hard mode, move up
		if(cursor_y + y_offset > 0) {
			// we will have 1 less line when this is done
			char *above_line = text_lines[cursor_y+y_offset-1];
            char *old_line = text_lines[cursor_y+y_offset];
			char *new_line = (char*)editor_malloc(strlen(above_line) + strlen(cur_line) + 1);
			uint16_t c = 0;
			for(uint16_t i=0;i<strlen(above_line);i++) new_line[c++] = above_line[i];
			uint16_t split = c;
			for(uint16_t i=0;i<strlen(cur_line);i++) new_line[c++] = cur_line[i];
			new_line[c] = 0;
			editor_free(above_line);
			text_lines[cursor_y+y_offset-1] = new_line;
			lines--;


            char** dest_text_lines = (char**)editor_malloc(sizeof(char*) * (lines));
            for(uint16_t i=0;i<cursor_y+y_offset;i++) {
                dest_text_lines[i] = text_lines[i];
            }
			for(uint16_t i=cursor_y+y_offset;i<lines;i++) {
				dest_text_lines[i] = text_lines[i+1];
			}
            editor_free(text_lines);
            editor_free(old_line);
            text_lines = dest_text_lines;
			ed_repaint_from_line(cursor_y + y_offset - 1);

			// Move the cursor up at the split
			move_cursor(split, cursor_y-1);

		} // else do nothing, we're at the top of the file
	}
}

void editor_tab() {
	for(uint8_t i=0;i<EDITOR_TAB_SPACES;i++) editor_insert_character(' ');
}

void editor_crlf() {
	dirty = 1;
	char* cur_line = text_lines[cursor_y + y_offset];
	char** dest_text_lines = (char**)editor_malloc(sizeof(char*) * (lines + 1));
	for(uint16_t i=0;i<cursor_y+y_offset+1;i++) {
		dest_text_lines[i] = text_lines[i];
	}
    // Count tabs at the beginning of this line and add them to the line below
    uint16_t space_count = 0;
    for(uint16_t i=0;i<strlen(cur_line);i++) {
        if(cur_line[i]==32) {
            space_count++;
        } else {
            i = strlen(cur_line) + 1; // end loop
        }
    }
    uint16_t tab_count = space_count / EDITOR_TAB_SPACES;

	if(cursor_x == strlen(cur_line)) {
		// We are at the end of the line, so just make an empty line underneath and move on
		dest_text_lines[cursor_y+y_offset+1] = (char*)editor_malloc(1+(tab_count*EDITOR_TAB_SPACES));
        uint16_t c =0;
        for(uint16_t i=0;i<tab_count;i++) {
            for(uint16_t j=0;j<EDITOR_TAB_SPACES;j++) {
                dest_text_lines[cursor_y+y_offset+1][c++] = 32; 
            }
        }
		dest_text_lines[cursor_y+y_offset+1][c] = 0;
	} else {
		// We are somewhere in the middle of the line, so split and copy
		// Get the text on cur line that has to go below
		uint16_t chars_to_copy = strlen(cur_line) - cursor_x;
		dest_text_lines[cursor_y+y_offset+1] = (char*)editor_malloc(chars_to_copy+1+(tab_count*EDITOR_TAB_SPACES));
		uint16_t i;
        uint16_t c =0;
        for(uint16_t i=0;i<tab_count;i++) {
            for(uint16_t j=0;j<EDITOR_TAB_SPACES;j++) {
                dest_text_lines[cursor_y+y_offset+1][c++] = 32; 
            }
        }        
		for(i=0;i<chars_to_copy;i++) {
			dest_text_lines[cursor_y+y_offset+1][c++] = dest_text_lines[cursor_y+y_offset][cursor_x+i];
		}
		dest_text_lines[cursor_y+y_offset+1][c] = 0;
		// Chop the old line, no need to realloc, i think we're ok
		dest_text_lines[cursor_y+y_offset][cursor_x] = 0;
	}
	// Copy the remaining lines below that were not impacted
	for(uint16_t i=cursor_y+y_offset+2;i<lines+1;i++) {
		dest_text_lines[i] = text_lines[i-1];
	}
	lines++;
	editor_free(text_lines);		
	text_lines = dest_text_lines;

	// Redraw everything from the split (going down, as scroll)
	ed_repaint_from_line(cursor_y + y_offset);
	// Update cursor
	move_cursor(tab_count*EDITOR_TAB_SPACES, cursor_y +1);
}




// Up and down move by one visual row, not by one file line: with wrapping those
// are different things, and the row is the one the cursor can see.
void editor_up() {
    char *s = text_lines[cursor_y + y_offset];
    uint16_t row_start = 0;
    const uint16_t sub = ed_sub_of_byte(s, cursor_x, &row_start);
    const uint16_t col = ed_col_between(s, row_start, cursor_x);
    if(sub > 0) {
        const uint16_t start = ed_row_start(s, sub-1);
        const uint16_t end = ed_row_end(s, start, ed_wrap_width());
        move_cursor(ed_byte_at_col(s, start, end, col), cursor_y);
    } else if(cursor_y + y_offset > 0) {
        char *d = text_lines[cursor_y + y_offset - 1];
        const uint16_t start = ed_row_start(d, ed_wrap_rows(d) - 1);
        move_cursor(ed_byte_at_col(d, start, strlen(d), col), cursor_y-1);
    }
}
void editor_down() {
    char *s = text_lines[cursor_y + y_offset];
    uint16_t row_start = 0;
    const uint16_t sub = ed_sub_of_byte(s, cursor_x, &row_start);
    const uint16_t col = ed_col_between(s, row_start, cursor_x);
    if(sub + 1 < ed_wrap_rows(s)) {
        const uint16_t start = ed_row_start(s, sub+1);
        const uint16_t end = ed_row_end(s, start, ed_wrap_width());
        move_cursor(ed_byte_at_col(s, start, end, col), cursor_y);
    } else if(cursor_y + y_offset < lines-1) {
        char *d = text_lines[cursor_y+1+y_offset];
        const uint16_t end = ed_row_end(d, 0, ed_wrap_width());
        move_cursor(ed_byte_at_col(d, 0, end, col), cursor_y+1);
    } 
}

void editor_right() {
    // easiest, just go right
    uint8_t tab = 0;
    if(cursor_x < strlen(text_lines[cursor_y + y_offset])) {
        // count spaces ahead , see there is EDITOR_TAB_SPACES in a row, move that many instead
        if(cursor_x + EDITOR_TAB_SPACES < (uint16_t)strlen(text_lines[cursor_y + y_offset])) {
            tab = 1;
            for(uint16_t i=cursor_x+1;i<cursor_x+EDITOR_TAB_SPACES;i++) {
                if(text_lines[cursor_y+y_offset][i] != 32) tab = 0;
            }
        }
        if(tab) {
            move_cursor(cursor_x + EDITOR_TAB_SPACES, cursor_y);
        } else {
            move_cursor(ed_next_byte(text_lines[cursor_y + y_offset], cursor_x), cursor_y);
        }
    } else {
        editor_down();
        editor_linestart();
    }
}
void editor_left() {
    // Easiest, if x is not zero, just move left
    uint8_t tab = 0;
    if(cursor_x > 0) {
        // count spaces behind , see there is EDITOR_TAB_SPACES in a row, move that many instead
        if(cursor_x - EDITOR_TAB_SPACES >= 0) {
            tab = 1;
            for(int16_t i=cursor_x-1;i>=cursor_x-EDITOR_TAB_SPACES;i--) {
                if(text_lines[cursor_y+y_offset][i] != 32) tab = 0;
            }
        }
        if(tab) {
            move_cursor(cursor_x - EDITOR_TAB_SPACES, cursor_y);
        } else {
            move_cursor(ed_prev_byte(text_lines[cursor_y + y_offset], cursor_x), cursor_y);
        }
    } else {
        // If x is at the left, go up a line
        editor_up();
        // And move x cursor to the end of line
        editor_lineend();
    }
}


void editor_yank() {
    char * yanked_line = text_lines[cursor_y+y_offset];
    if(strlen(yanked_line)) {
        dirty = 1;
    	if(yank) editor_free(yank);
    	yank = (char*)editor_malloc(strlen(yanked_line)+1);
    	for(uint16_t i=0;i<strlen(yanked_line);i++) yank[i] = yanked_line[i];
    	yank[strlen(yanked_line)] = 0;
    	// Now remove this line from the text_lines
    	for(uint16_t i=cursor_y+y_offset;i<lines-1;i++) {
    		text_lines[i] = text_lines[i+1];
    	}
    	lines--;
    	// Got a crash here when yanking twice without an unyank
    	editor_free(yanked_line);
    	ed_repaint_from_line(cursor_y + y_offset);
    	move_cursor(0, cursor_y);
    } else {
        editor_backspace();
        editor_down();
    }
}

void editor_unyank() {
	if(yank) {
		dirty = 1;
		//dbg("unyanking ###%s###\n", yank);
		char** dest_text_lines = (char**)editor_malloc(sizeof(char*) * (lines + 1));
		for(uint16_t i=0;i<cursor_y+y_offset;i++) dest_text_lines[i] = text_lines[i];
		dest_text_lines[cursor_y+y_offset] = (char*)editor_malloc(strlen(yank)+1);
		for(uint16_t i=0;i<strlen(yank);i++) dest_text_lines[cursor_y+y_offset][i] = yank[i];
		dest_text_lines[cursor_y+y_offset][strlen(yank)] = 0;
		for(uint16_t i=cursor_y+y_offset;i<lines;i++) {
			dest_text_lines[i+1] = text_lines[i];
		}
		lines++;
		editor_free(text_lines);
		text_lines = dest_text_lines;
		ed_repaint_from_line(cursor_y + y_offset);
		move_cursor(0,cursor_y);
        editor_down();
	}
}


void editor_search(char * search_string) {
    if(strlen(search_string)) {
        uint8_t found = 0;
        //dbg("starting search on line %d\n", y_offset + cursor_y);
        for(uint16_t i=y_offset+cursor_y;i<lines+y_offset+cursor_y;i++) {
            uint16_t actual_line = i % lines; // wrap around
            //dbg("wrap around actual line to search is %d\n", actual_line);
            int16_t offset = 0;
            if(strlen(text_lines[actual_line])) {
                while(!found && offset < (uint16_t)(strlen(text_lines[actual_line])-1)) {
                    //dbg("found was %d and offset %d was < %d\n", found, offset, (strlen(text_lines[actual_line])-1));
                    char * ret = strstr(text_lines[actual_line]+offset, search_string);
                    if(ret) {
                        //dbg("found match at line %d and col %d. offset %d\n", actual_line, ret - text_lines[actual_line] + offset, offset);
                        // See if this is before our last search result
                        if((y_offset + cursor_y == actual_line) && (ret-text_lines[actual_line]+offset <= cursor_x)) {
                            //dbg("skipping match because already seen. cursor line %d x %d\n", y_offset + cursor_y, cursor_x);
                            // it was, keep looking on this line
                            offset=(ret-text_lines[actual_line]+offset)+1;
                        } else {
                            // A new find. move_cursor() puts it on screen by
                            // itself, because it is the only thing that knows how
                            // many rows the lines above the hit take up. This used
                            // to guess at ten lines of context and could underflow
                            // y_offset doing it.
                            move_cursor(ret-text_lines[actual_line]+offset, (int16_t)actual_line - (int16_t)y_offset);
                            //dbg("moved cursor to x %d y %d\n", ret-text_lines[actual_line]+offset, actual_line-y_offset);
                            found = 1; // we're done
                        }
                    } else { //nothing found  on this line, go to the next
                        offset = strlen(text_lines[actual_line])+2;
                        //dbg("setting offset to %d\n", offset);
                    }
                    if(found) i = lines+y_offset+cursor_y+1;
                } // end found
            } // end strlen
        } // for each line
        if(!found) {
            //dbg("nothing found\n");
        }
    } else {
        //dbg("no search string given\n");
    }
    
}


void process_char(int c) {
    if(editor_mode == EDITOR_PROMPT_SEARCH || editor_mode == EDITOR_PROMPT_SAVE || editor_mode == EDITOR_PROMPT_READ) {
        if(c>31 && c<127) {
            prompted_string[prompted_count++] = c;
            TFB[EDITOR_STATUS_ROW*TFB_COLS+prompted_count+strlen(current_prompt)] = c;
            paint_tfb(EDITOR_STATUS_ROW);
            display_tfb_update(EDITOR_STATUS_ROW);
        }
        if(c==3) {
            editor_mode=EDITOR_NORMAL;
            move_cursor(cursor_x,cursor_y);
        }
        if(c==127 || c==8) {
            if(prompted_count>0) {
                prompted_string[prompted_count] = 0;
                TFB[EDITOR_STATUS_ROW*TFB_COLS+prompted_count+strlen(current_prompt)] = ' ';
                prompted_count--; // now pc is 4
                paint_tfb(EDITOR_STATUS_ROW);
                display_tfb_update(EDITOR_STATUS_ROW);
            }
        }
        if(c==13 || c == 10) {
            prompted_string[prompted_count] = 0;
            if(strlen(prompted_string)==0) {
                dbg("no text entered\n");
            } else {
                //dbg("str %s\n", prompted_string); 
                if(editor_mode == EDITOR_PROMPT_SAVE) {
                    strcpy(fn, prompted_string);
                    editor_save();
                } else if(editor_mode==EDITOR_PROMPT_READ) {
                    if(file_exists(prompted_string)) {
                        editor_open_file(prompted_string);
                    } else {
                        dbg("no such file %s\n", prompted_string);
                    }
                } else if(editor_mode==EDITOR_PROMPT_SEARCH) {
                    editor_search(prompted_string);
                }
            }
            editor_mode = EDITOR_NORMAL;
            move_cursor(cursor_x,cursor_y);
        } 
    } else {
    	//dbg("Got char %d\n", c);
    	if(c==127 || c==8) { // backspace
    		editor_backspace();
    	} else if(c == 9) { // tab, control-I
    		editor_tab();
    	} else if(c==10 || c == 13) { // CRLF
    		editor_crlf();
    	} else if(c == 3) {  // control-C 
            // we should trap this and ... what?
    	} else if(c ==11) { // control-K, yank
    		editor_yank();
    	} else if(c== 21) { // control-U, unyank
    		editor_unyank();
    	} else if(c==15) { // control-O, save as 
            prompt_for_string("Save as: ", EDITOR_PROMPT_SAVE);
        } else if(c==18) { // control-R, read into
            prompt_for_string("Read file: ",EDITOR_PROMPT_READ);
    	} else if(c==23) { // control-W, "where is" aka search TODO 
            prompt_for_string("Search string: ", EDITOR_PROMPT_SEARCH);
    	} else if(c==24) { // control-X, save (no ask)
            if(strlen(fn)>0) {
                editor_save();
            } else {
                prompt_for_string("Save as: ", EDITOR_PROMPT_SAVE);
            }
    	} else if(c == 1) { // control-A, start of line
    		editor_linestart();
    	} else if(c == 5) { // control-E, end of line
    		editor_lineend();
    	} else if(c==25) { // control Y, page up
    		editor_page_up();
    	} else if(c==22) { // control V, page down 
    		editor_page_down();
    	} else if(c == 259) { editor_up(); 
    	} else if(c == 258) { editor_down(); 
    	} else if(c == 260) { editor_left(); 
    	} else if(c == 261) { editor_right(); 
    	} else if(c == 330 || c == 262) { editor_right(); editor_backspace(); 
    	} else if(c>31 && c<127) {
    		editor_insert_character(c);
    	} else {
            dbg("not supported %d\n", c);
    		// Ignore unsupported keycodes...
    	}
    }
}


void editor_start(const char * filename) {
    mc = 0; 
    fc = 0;
    prompted_string[0] = 0;
    current_prompt[0] = 0;
    prompted_count = 0;
    editor_mode = EDITOR_NORMAL;
    lines =0;
    dirty = 0;
    y_offset = 0;
    y_sub = 0;
    cursor_y = 0;
    cursor_x = 0;
    cursor_col = 0;
    cursor_row = 0;
    vrow_count = 0;
    fn[0] = 0;

    if(filename != NULL) { 
        strcpy(fn, filename);
		editor_open_file(fn);

	} else {
		//dbg("no filename given\n");
        // In this case, let's just make a first text_line
        editor_new_file();
	}
	move_cursor(0,0);
	y_offset = 0;
}

void editor_key(int c) {
	process_char(c);
}

// stuff is still in RAM, just redraw
void editor_activate() {
    paint_tfb(0);
    move_cursor(cursor_x,cursor_y);
}

void editor_deinit() {
    //restore_tfb();
    for(uint16_t i=0;i<lines;i++) {
        //delay_ms(1);
        editor_free(text_lines[i]);
    }
    editor_free(text_lines);
    if(yank) editor_free(yank);
    yank = 0;
    // this is usually the case because the TFB is restored after deinit 
    //if(mc != fc) dbg("mc %d fc %d\n", mc, fc);
}



