#include "kernel.h"
#include "util.h"//my_strdup function,color macro
#include <unistd.h>
#include <fcntl.h>
#include <string>

#define CTRL_KEY(k) ((k) & 0x1f)
#define KILO_TAB_STOP 8

/* ---------------- 高亮类型 ---------------- */
#define HL_NORMAL     0
#define HL_COMMENT    1
#define HL_KEYWORD1   2   // 特殊形式/关键字（黄）
#define HL_KEYWORD2   3   // 内置函数（绿）
#define HL_STRING     4   // 字符串（品红）
#define HL_NUMBER     5   // 数字（红）

typedef struct erow
{
    int size;
    char *chars;
    char *render;
    int rsize;
    unsigned char *hl;   // 每个字符的高亮类型
} erow;

struct abuf
{
    char *b;
    int len;
};

#define ABUF_INIT {NULL, 0}

/* ---------------- Lisp 关键字表 ---------------- */
/* 末尾带 '|' 的归入 HL_KEYWORD2（绿色），否则 HL_KEYWORD1（黄色） */
char *LISP_HL_keywords[] = {
    // 特殊形式 / 宏（黄色）
    "defun", "defvar", "defparameter", "defconstant", "defmacro",
    "lambda", "let", "let*", "letrec", "flet", "labels",
    "if", "when", "unless", "cond", "case", "begin", "progn",
    "do", "loop", "set!", "setq", "setf", "quote", "quasiquote",
    "unquote", "unquote-splicing", "define", "define-syntax",
    "syntax-rules", "and", "or", "not", "delay", "cons-stream",
    // 内置函数（绿色）
    "car|", "cdr|", "cons|", "list|", "append|", "reverse|",
    "nth|", "length|", "map|", "for-each|", "filter|",
    "assoc|", "member|", "memq|", "find|", "position|",
    "display|", "newline|", "write|", "read|",
    "+|", "-|", "*|", "/|", "=|", ">|", "<|", ">=|", "<=|",
    "eq?|", "eqv?|", "equal?|", "null?|", "pair?|", "list?|",
    "number?|", "string?|", "symbol?|", "procedure?|",
    "apply|", "vector|", "vector-ref|", "vector-set!|",
    "string-append|", "string-length|", "substring|",
    NULL
};

struct editorSyntax {
    char **keywords;
    char *singleline_comment_start;
};

struct editorSyntax HLDB[] = {
    { LISP_HL_keywords, ";" }
};
#define HLDB_ENTRIES (sizeof(HLDB) / sizeof(HLDB[0]))

/* ---------------- 编辑器配置 ---------------- */
struct editorConfig
{
    int cx, cy;
    int rx;
    int rowoff;
    int coloff;
    int screenrows = 25;
    int screencols = 80;
    int numrows;
    erow *row;
    char *filename;
    int dirty;
    int linenum_width;          // 行号列总宽度（含分隔空格）
    struct editorSyntax *syntax;
};

struct editorConfig E;

enum editorKey
{
    BACKSPACE = 127,
    ARROW_LEFT = 1,
    ARROW_RIGHT,
    ARROW_UP,
    ARROW_DOWN,
    PAGE_UP,
    PAGE_DOWN
};

void initEditor()
{
    CKernel::Get()->setRaw();

    CKernel::Get()->clear();

    E.cx = 0;
    E.cy = 0;
    E.rx = 0;
    E.rowoff = 0;
    E.coloff = 0;
    E.numrows = 0;
    E.row = NULL;
    E.filename = NULL;
    E.dirty = 0;
    E.linenum_width = 0;
    E.syntax = NULL;
    E.screenrows -= 2;
}

void abAppend(struct abuf *ab, const char *s, int len)
{
    char *neww = (char *)realloc(ab->b, ab->len + len);

    if (neww == NULL)
        return;
    memcpy(&neww[ab->len], s, len);
    ab->b = neww;
    ab->len += len;
}

void abFree(struct abuf *ab)
{
    free(ab->b);
}

/* ---------------- 行号宽度 ---------------- */
void editorUpdateLinenumWidth()
{
    int digits = 1;
    int n = E.numrows > 0 ? E.numrows : 1;
    while (n >= 10)
    {
        n /= 10;
        digits++;
    }
    E.linenum_width = digits + 1;
}

/* ---------------- 语法高亮 ---------------- */
int is_lisp_separator(int c)
{
    return c == '\0' || isspace(c) || strchr("()[]{}'`;,", c) != NULL;
}

void editorUpdateSyntax(erow *row)
{
    row->hl = (unsigned char *)realloc(row->hl, row->rsize);
    if (row->rsize > 0)
        memset(row->hl, HL_NORMAL, row->rsize);

    if (E.syntax == NULL) return;

    char **keywords = E.syntax->keywords;
    char *scs = E.syntax->singleline_comment_start;
    int scs_len = scs ? strlen(scs) : 0;

    int i = 0;
    while (i < row->rsize) {
        char c = row->render[i];

        // 单行注释
        if (scs_len && !strncmp(&row->render[i], scs, scs_len)) {
            memset(&row->hl[i], HL_COMMENT, row->rsize - i);
            break;
        }

        // 字符串
        if (c == '"') {
            row->hl[i++] = HL_STRING;
            while (i < row->rsize) {
                row->hl[i] = HL_STRING;
                if (row->render[i] == '\\' && i + 1 < row->rsize) {
                    row->hl[i + 1] = HL_STRING;
                    i += 2;
                    continue;
                }
                if (row->render[i] == '"') { i++; break; }
                i++;
            }
            continue;
        }

        // 数字
        if (isdigit(c)) {
            row->hl[i++] = HL_NUMBER;
            while (i < row->rsize && (isdigit(row->render[i]) || row->render[i] == '.'))
                row->hl[i++] = HL_NUMBER;
            continue;
        }

        // 分隔符跳过
        if (is_lisp_separator(c)) {
            i++;
            continue;
        }

        // 关键字匹配
        int matched = 0;
        for (int j = 0; keywords[j]; j++) {
            int klen = strlen(keywords[j]);
            int kw2 = (keywords[j][klen - 1] == '|');
            if (kw2) klen--;

            if (!strncmp(&row->render[i], keywords[j], klen) &&
                is_lisp_separator(row->render[i + klen])) {
                memset(&row->hl[i], kw2 ? HL_KEYWORD2 : HL_KEYWORD1, klen);
                i += klen;
                matched = 1;
                break;
            }
        }
        if (matched) continue;

        i++;
    }
}

int editorSyntaxToColor(int hl)
{
    switch (hl) {
    case HL_COMMENT:  return 36;  // 青色
    case HL_KEYWORD1: return 33;  // 黄色（特殊形式）
    case HL_KEYWORD2: return 32;  // 绿色（内置函数）
    case HL_STRING:   return 35;  // 品红
    case HL_NUMBER:   return 31;  // 红色
    default:          return 37;  // 白色
    }
}

void editorSelectSyntaxHighlight(char *filename)
{
    E.syntax = NULL;
    if (filename == NULL) return;

    char *ext = strrchr(filename, '.');
    if (ext && (!strcmp(ext, ".scm") || !strcmp(ext, ".lisp") ||
                !strcmp(ext, ".lsp") || !strcmp(ext, ".el"))) {
        E.syntax = &HLDB[0];
    }
}

/* ---------------- 行更新 ---------------- */
void editorUpdateRow(erow *row)
{
    int tabs = 0;
    int j;
    for (j = 0; j < row->size; j++)
        if (row->chars[j] == '\t')
            tabs++;

    free(row->render);
    row->render = (char *)malloc(row->size + tabs * (KILO_TAB_STOP - 1) + 1);

    int idx = 0;
    for (j = 0; j < row->size; j++)
    {
        if (row->chars[j] == '\t')
        {
            row->render[idx++] = ' ';
            while (idx % KILO_TAB_STOP != 0)
                row->render[idx++] = ' ';
        }
        else
        {
            row->render[idx++] = row->chars[j];
        }
    }
    row->render[idx] = '\0';
    row->rsize = idx;

    editorUpdateSyntax(row);
}

/* ---------------- 绘制 ---------------- */
void editorDrawRows(struct abuf *ab)
{
    int y;
    for (y = 0; y < E.screenrows; y++)
    {
        int filerow = y + E.rowoff;

        if (filerow < E.numrows)
        {
            // 行号（右对齐 + 空格）
            char numbuf[32];
            int n = snprintf(numbuf, sizeof(numbuf), "%d", filerow + 1);
            int pad = E.linenum_width - 1 - n;
            if (pad < 0) pad = 0;
            for (int i = 0; i < pad; i++)
                abAppend(ab, " ", 1);
            abAppend(ab, numbuf, n);
            abAppend(ab, " ", 1);

            // 文本（按高亮分段着色）
            int len = E.row[filerow].rsize - E.coloff;
            if (len < 0)
                len = 0;
            int avail = E.screencols - E.linenum_width;
            if (avail < 0) avail = 0;
            if (len > avail)
                len = avail;

            erow *row = &E.row[filerow];
            int current_color = -1;
            for (int i = 0; i < len; i++) {
                int idx = E.coloff + i;
                int color = editorSyntaxToColor(row->hl[idx]);
                if (color != current_color) {
                    char cbuf[16];
                    int clen = snprintf(cbuf, sizeof(cbuf), "\x1b[%dm", color);
                    abAppend(ab, cbuf, clen);
                    current_color = color;
                }
                abAppend(ab, &row->render[idx], 1);
            }
            abAppend(ab, "\x1b[39m", 5);  // 恢复默认前景色

            abAppend(ab, "\x1b[K", 3);
            abAppend(ab, "\r\n", 2);
        }
        else
        {
            // 空行：行号列占位 + ~
            for (int i = 0; i < E.linenum_width; i++)
                abAppend(ab, " ", 1);
            abAppend(ab, "~", 1);
            abAppend(ab, "\x1b[K", 3);
            abAppend(ab, "\r\n", 2);
        }
    }
}

int editorRowCxToRx(erow *row, int cx)
{
    int rx = 0;
    int j;
    for (j = 0; j < cx; j++)
    {
        if (row->chars[j] == '\t')
            rx += (KILO_TAB_STOP - 1) - (rx % KILO_TAB_STOP);
        rx++;
    }
    return rx;
}

void editorScroll()
{
    E.rx = 0;
    if (E.cy < E.numrows)
    {
        E.rx = editorRowCxToRx(&E.row[E.cy], E.cx);
    }

    if (E.cy < E.rowoff)
    {
        E.rowoff = E.cy;
    }
    if (E.cy >= E.rowoff + E.screenrows)
    {
        E.rowoff = E.cy - E.screenrows + 1;
    }

    int textcols = E.screencols - E.linenum_width;
    if (textcols < 1) textcols = 1;

    if (E.rx < E.coloff)
    {
        E.coloff = E.rx;
    }
    if (E.rx >= E.coloff + textcols)
    {
        E.coloff = E.rx - textcols + 1;
    }
}

void editorRefreshScreen()
{
    editorUpdateLinenumWidth();
    editorScroll();

    struct abuf ab = ABUF_INIT;

    abAppend(&ab, "\x1b[?25l", 6); // Cursor invisible
    abAppend(&ab, "\x1b[H", 3);    // Cursor home

    editorDrawRows(&ab);

    char buf[32];
    snprintf(buf, sizeof(buf), "\x1b[%d;%dH",
             (E.cy - E.rowoff) + 1,
             (E.rx - E.coloff) + 1 + E.linenum_width);

    abAppend(&ab, buf, strlen(buf));

    abAppend(&ab, "\x1b[?25h", 6); // Normal cursor visible

    write(STDOUT_FILENO, ab.b, ab.len);
    abFree(&ab);
}

/* ---------------- 光标移动 ---------------- */
void editorMoveCursor(int key)
{
    erow *row = (E.cy >= E.numrows) ? NULL : &E.row[E.cy];

    switch (key)
    {
    case ARROW_LEFT:
        if (E.cx != 0)
        {
            E.cx--;
        }
        else if (E.cy > 0)
        {
            E.cy--;
            E.cx = E.row[E.cy].size;
        }
        break;
    case ARROW_RIGHT:
        if (row && E.cx < row->size)
        {
            E.cx++;
        }
        else if (row && E.cx == row->size)
        {
            E.cy++;
            E.cx = 0;
        }
        break;
    case ARROW_UP:
        if (E.cy != 0)
        {
            E.cy--;
        }
        break;
    case ARROW_DOWN:
        if (E.cy < E.numrows)
        {
            E.cy++;
        }
        break;
    }

    row = (E.cy >= E.numrows) ? NULL : &E.row[E.cy];
    int rowlen = row ? row->size : 0;
    if (E.cx > rowlen)
    {
        E.cx = rowlen;
    }
}

/* ---------------- 翻页 ---------------- */
void editorPageUp()
{
    E.cy -= E.screenrows;
    if (E.cy < 0)
        E.cy = 0;
}

void editorPageDown()
{
    E.cy += E.screenrows;
    if (E.cy >= E.numrows)
        E.cy = E.numrows > 0 ? E.numrows - 1 : 0;
}

/* ---------------- 编辑操作 ---------------- */
void editorRowInsertChar(erow *row, int at, int c)
{
    if (at < 0 || at > row->size)
        at = row->size;

    row->chars = (char *)realloc(row->chars, row->size + 2);

    memmove(&row->chars[at + 1], &row->chars[at], row->size - at + 1);
    row->size++;
    row->chars[at] = c;
    editorUpdateRow(row);
    E.dirty++;
}

char *editorRowsToString(int *buflen)
{
    int totlen = 0;
    int j;

    for (j = 0; j < E.numrows; j++)
        totlen += E.row[j].size + 1;

    *buflen = totlen;

    char *buf = (char *)malloc(totlen);
    char *p = buf;
    for (j = 0; j < E.numrows; j++)
    {
        memcpy(p, E.row[j].chars, E.row[j].size);
        p += E.row[j].size;
        *p = '\n';
        p++;
    }

    return buf;
}

void editorSave(char *fileName)
{
    int len;
    char *buf = editorRowsToString(&len);

    int fd = open(fileName, O_RDWR | O_CREAT);

    write(fd, buf, len);
    E.dirty = 0;
    close(fd);

    free(buf);
}

int editorReadKey()
{
    int nread;
    char c;
    while ((nread = read(STDIN_FILENO, &c, 1)) != 1)
    {
    }

    if (c == '\x1b')
    {
        char seq[3];

        if (read(STDIN_FILENO, &seq[0], 1) != 1)
            return '\x1b';
        if (read(STDIN_FILENO, &seq[1], 1) != 1)
            return '\x1b';

        if (seq[0] == '[')
        {
            if (seq[1] >= '0' && seq[1] <= '9')
            {
                // 带数字的转义序列，如 \x1b[5~ / \x1b[6~
                if (read(STDIN_FILENO, &seq[2], 1) != 1)
                    return '\x1b';
                if (seq[2] == '~')
                {
                    switch (seq[1])
                    {
                    case '5':
                        return PAGE_UP;
                    case '6':
                        return PAGE_DOWN;
                    }
                }
            }
            else
            {
                switch (seq[1])
                {
                case 'A':
                    return ARROW_UP;
                case 'B':
                    return ARROW_DOWN;
                case 'C':
                    return ARROW_RIGHT;
                case 'D':
                    return ARROW_LEFT;
                }
            }
        }

        return '\x1b';
    }
    else
    {
        return c;
    }
}

void editorRowDelChar(erow *row, int at)
{
    if (at < 0 || at >= row->size)
        return;
    memmove(&row->chars[at], &row->chars[at + 1], row->size - at);
    row->size--;
    editorUpdateRow(row);
    E.dirty++;
}

void editorRowAppendString(erow *row, char *s, size_t len)
{
    row->chars = (char *)realloc(row->chars, row->size + len + 1);
    memcpy(&row->chars[row->size], s, len);
    row->size += len;
    row->chars[row->size] = '\0';
    editorUpdateRow(row);
    E.dirty++;
}

void editorFreeRow(erow *row)
{
    free(row->render);
    free(row->chars);
    free(row->hl);
}

void editorDelRow(int at)
{
    if (at < 0 || at >= E.numrows)
        return;
    editorFreeRow(&E.row[at]);
    memmove(&E.row[at], &E.row[at + 1], sizeof(erow) * (E.numrows - at - 1));
    E.numrows--;
    E.dirty++;
}

void editorDelChar()
{
    if (E.cy == E.numrows)
        return;
    if (E.cx == 0 && E.cy == 0)
        return;

    erow *row = &E.row[E.cy];
    if (E.cx > 0)
    {
        editorRowDelChar(row, E.cx - 1);
        E.cx--;
    }
    else
    {
        E.cx = E.row[E.cy - 1].size;
        editorRowAppendString(&E.row[E.cy - 1], row->chars, row->size);
        editorDelRow(E.cy);
        E.cy--;
    }
}

void editorInsertRow(int at, char *s, size_t len)
{
    if (at < 0 || at > E.numrows) return;

    E.row = (erow*)realloc(E.row, sizeof(erow) * (E.numrows + 1));
    memmove(&E.row[at + 1], &E.row[at], sizeof(erow) * (E.numrows - at));

    E.row[at].size = len;
    E.row[at].chars = (char*)malloc(len + 1);
    memcpy(E.row[at].chars, s, len);
    E.row[at].chars[len] = '\0';

    E.row[at].rsize = 0;
    E.row[at].render = NULL;
    E.row[at].hl = NULL;
    editorUpdateRow(&E.row[at]);

    E.numrows++;
    E.dirty++;
}

void editorInsertChar(int c)
{
    if (E.cy == E.numrows)
    {
        editorInsertRow(E.numrows, "", 0);
    }
    editorRowInsertChar(&E.row[E.cy], E.cx, c);
    E.cx++;
}

void editorInsertNewline()
{
    if (E.cx == 0)
    {
        editorInsertRow(E.cy, "", 0);
    }
    else
    {
        erow *row = &E.row[E.cy];
        editorInsertRow(E.cy + 1, &row->chars[E.cx], row->size - E.cx);
        row = &E.row[E.cy];
        row->size = E.cx;
        row->chars[row->size] = '\0';
        editorUpdateRow(row);
    }
    E.cy++;
    E.cx = 0;
}

void editorOpen(char *filename)
{
    free(E.filename);
    E.filename = my_strdup(filename);

    editorSelectSyntaxHighlight(filename);

    FILE *fp = fopen(filename, "r");

    char *line = NULL;
    size_t linecap = 0;
    ssize_t linelen;
    while ((linelen = my_getline(&line, &linecap, fp)) != -1)
    {
        while (linelen > 0 && (line[linelen - 1] == '\n' ||
                               line[linelen - 1] == '\r'))
            linelen--;
        editorInsertRow(E.numrows, line, linelen);
    }
    free(line);
    fclose(fp);
    E.dirty = 0;

    editorUpdateLinenumWidth();
}

char editorProcessKeypress()
{
    int c = editorReadKey();

    switch (c)
    {
    case '\n':
        editorInsertNewline();
        return 'x';

    case CTRL_KEY('q'):
        return 'q';

    case CTRL_KEY('s'):
        return 's';

    case BACKSPACE:
        editorDelChar();
        return 'x';

    case ARROW_UP:
    case ARROW_DOWN:
    case ARROW_LEFT:
    case ARROW_RIGHT:
        editorMoveCursor(c);
        return 'x';

    case PAGE_UP:
        editorPageUp();
        return 'x';

    case PAGE_DOWN:
        editorPageDown();
        return 'x';

    default:
        editorInsertChar(c);
        return 'x';
    }
}

void edit1(char* fileName)
{
    initEditor();

    if (file_exists(fileName))
    {
        editorOpen(fileName);
    }

    while (1)
    {
        editorRefreshScreen();

        char a = editorProcessKeypress();
        if (a == 's')
        {
            editorSave(fileName);
        }
        else if (a == 'q')
        {
            break;
        }
    }

    CKernel::Get()->clear();

    CKernel::Get()->restoreMode();

    CKernel::Get()->setNormal();
}