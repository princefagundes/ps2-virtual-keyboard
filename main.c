
#include <kernel.h>
#include <delaythread.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <libpad.h>
#include <tamtypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dma.h>
#include <graph.h>
#include <graph_vram.h>
#include <gs_psm.h>
#include <draw.h>
#include <packet.h>

#define SCREEN_W 640
#define SCREEN_H 448
#define PAD_PORT 0
#define PAD_SLOT 0

#define TEXT_MAX 160
#define KEY_COUNT 57

static unsigned char pad_buffer[256] __attribute__((aligned(64)));
static framebuffer_t frame;
static zbuffer_t z;
static packet_t *packet;

static char typed_text[TEXT_MAX];
static int text_length = 0;
static int keyboard_caps = 0;
static int keyboard_shift = 0;
static int keyboard_ctrl = 0;
static int keyboard_alt = 0;
static int keyboard_win = 0;
static int keyboard_selection = 0;
static int enter_pressed = 0;

static const int row_start[5] = {0, 12, 24, 36, 48};
static const int row_count[5] = {12, 12, 12, 12, 9};

static const char *key_labels[48] = {
    "1","2","3","4","5","6","7","8","9","0","-","=",
    "q","w","e","r","t","y","u","i","o","p","[","]",
    "a","s","d","f","g","h","j","k","l",";","'","\\",
    "z","x","c","v","b","n","m",",",".","/","?","@"
};

static const char *special_labels[9] = {
    "CAPS", "SHIFT", "CTRL", "ALT", "WIN",
    "TAB", "SPACE", "BKSP", "ENTER"
};

static qword_t *keyboard_print_small_text(
    qword_t *q, const char *text, int x, int y,
    int r, int g, int b);

static qword_t *keyboard_print_small_text(
    qword_t *q, const char *text, int x, int y,
    int r, int g, int b)
{
    /* Fonte 5x7: alfabeto completo e numeros de 0 a 9. */
    static const unsigned char glyphs[36][7] = {
        {14,17,17,31,17,17,17}, /* A */
        {30,17,17,30,17,17,30}, /* B */
        {14,17,16,16,16,17,14}, /* C */
        {30,17,17,17,17,17,30}, /* D */
        {31,16,16,30,16,16,31}, /* E */
        {31,16,16,30,16,16,16}, /* F */
        {14,17,16,23,17,17,15}, /* G */
        {17,17,17,31,17,17,17}, /* H */
        {14,4,4,4,4,4,14},      /* I */
        {7,2,2,2,18,18,12},     /* J */
        {17,18,20,24,20,18,17}, /* K */
        {16,16,16,16,16,16,31}, /* L */
        {17,27,21,21,17,17,17}, /* M */
        {17,25,25,21,19,19,17}, /* N */
        {14,17,17,17,17,17,14}, /* O */
        {30,17,17,30,16,16,16}, /* P */
        {14,17,17,17,21,18,13}, /* Q */
        {30,17,17,30,20,18,17}, /* R */
        {15,16,16,14,1,1,30},   /* S */
        {31,4,4,4,4,4,4},       /* T */
        {17,17,17,17,17,17,14}, /* U */
        {17,17,17,17,17,10,4},  /* V */
        {17,17,17,21,21,21,10}, /* W */
        {17,17,10,4,10,17,17},  /* X */
        {17,17,10,4,4,4,4},     /* Y */
        {31,1,2,4,8,16,31},     /* Z */

        {14,17,19,21,25,17,14}, /* 0 */
        {4,12,4,4,4,4,14},      /* 1 */
        {14,17,1,2,4,8,31},     /* 2 */
        {30,1,1,14,1,1,30},     /* 3 */
        {2,6,10,18,31,2,2},     /* 4 */
        {31,16,16,30,1,1,30},   /* 5 */
        {14,16,16,30,17,17,14}, /* 6 */
        {31,1,2,4,8,8,8},       /* 7 */
        {14,17,17,14,17,17,14}, /* 8 */
        {14,17,17,15,1,1,14}    /* 9 */
    };

    static const unsigned char colon[7] = {0,4,4,0,4,4,0};
    static const unsigned char period[7] = {0,0,0,0,0,12,12};
    /* Fonte bitmap propria para letras minusculas (a-z). */
    static const unsigned char lowercase_glyphs[26][7] = {
        {0,0,14,1,15,17,15},   /* a */
        {16,16,22,25,17,17,30},/* b */
        {0,0,14,16,16,17,14},  /* c */
        {1,1,13,19,17,17,15},  /* d */
        {0,0,14,17,31,16,14},  /* e */
        {6,9,8,28,8,8,8},      /* f */
        {0,15,17,17,15,1,14},  /* g */
        {16,16,22,25,17,17,17},/* h */
        {4,0,12,4,4,4,14},     /* i */
        {2,0,6,2,2,18,12},     /* j */
        {16,16,18,20,24,20,18},/* k */
        {12,4,4,4,4,4,14},     /* l */
        {0,0,26,21,21,21,21},  /* m */
        {0,0,22,25,17,17,17},  /* n */
        {0,0,14,17,17,17,14},  /* o */
        {0,30,17,17,30,16,16}, /* p */
        {0,15,17,17,15,1,1},   /* q */
        {0,0,22,25,16,16,16},  /* r */
        {0,0,15,16,14,1,30},   /* s */
        {8,8,28,8,8,9,6},      /* t */
        {0,0,17,17,17,19,13},  /* u */
        {0,0,17,17,17,10,4},   /* v */
        {0,0,17,17,21,21,10},  /* w */
        {0,0,17,10,4,10,17},   /* x */
        {0,17,17,17,15,1,14},  /* y */
        {0,0,31,2,4,8,31}      /* z */
    };

    static const unsigned char hyphen[7] = {0,0,0,31,0,0,0};
    static const unsigned char slash[7] = {1,2,2,4,8,8,16};
    static const unsigned char exclamation[7] = {4,4,4,4,4,0,4};
    static const unsigned char comma[7] = {0,0,0,0,0,4,8};
    static const unsigned char semicolon[7] = {0,4,4,0,4,4,8};
    static const unsigned char equals[7] = {0,0,31,0,31,0,0};
    static const unsigned char plus[7] = {0,4,4,31,4,4,0};
    static const unsigned char underscore[7] = {0,0,0,0,0,0,31};

    static const unsigned char at_sign[7] = {14,17,23,21,23,16,14};
    static const unsigned char hash[7] = {10,10,31,10,31,10,10};
    static const unsigned char dollar[7] = {4,15,20,14,5,30,4};
    static const unsigned char percent[7] = {24,25,2,4,8,19,3};
    static const unsigned char ampersand[7] = {12,18,20,8,21,18,13};
    static const unsigned char asterisk[7] = {0,4,21,14,21,4,0};
    static const unsigned char left_paren[7] = {2,4,8,8,8,4,2};
    static const unsigned char right_paren[7] = {8,4,2,2,2,4,8};
    static const unsigned char left_bracket[7] = {14,8,8,8,8,8,14};
    static const unsigned char right_bracket[7] = {14,2,2,2,2,2,14};
    static const unsigned char backslash[7] = {16,8,8,4,2,2,1};
    static const unsigned char left_brace[7] = {3,4,4,8,4,4,3};
    static const unsigned char right_brace[7] = {24,4,4,2,4,4,24};
    static const unsigned char less_than[7] = {2,4,8,16,8,4,2};
    static const unsigned char greater_than[7] = {8,4,2,1,2,4,8};
    static const unsigned char tilde[7] = {0,0,9,22,0,0,0};
    static const unsigned char caret[7] = {4,10,17,0,0,0,0};
    static const unsigned char pipe[7] = {4,4,4,4,4,4,4};
    static const unsigned char apostrophe[7] = {4,4,2,0,0,0,0};
    static const unsigned char quotation[7] = {10,10,5,0,0,0,0};
    static const unsigned char question[7] = {14,17,1,2,4,0,4};

    while (*text) {
        unsigned char ch = (unsigned char)*text++;
        const unsigned char *glyph = NULL;
        int row;
        int cedilla = 0;

        /*
         * Reconhece Ç (C3 87) e ç (C3 A7) em UTF-8,
         * preservando maiusculas e minusculas.
         */
        if (ch == 0xC3 && (*text == (char)0x87 ||
                           *text == (char)0xA7)) {
            cedilla = 1;
            ch = (*text == (char)0xA7) ? 'c' : 'C';
            text++;
        }


        if (ch == ' ') {
            x += 4;
            continue;
        } else if (ch >= 'a' && ch <= 'z') {
            glyph = lowercase_glyphs[ch - 'a'];
        } else if (ch >= 'A' && ch <= 'Z') {
            glyph = glyphs[ch - 'A'];
        } else if (ch >= '0' && ch <= '9') {
            glyph = glyphs[26 + ch - '0'];
        } else if (ch == ':') {
            glyph = colon;
        } else if (ch == '.') {
            glyph = period;
        } else if (ch == '-') {
            glyph = hyphen;
        } else if (ch == '/') {
            glyph = slash;
        } else if (ch == '!') {
            glyph = exclamation;
        } else if (ch == ',') {
            glyph = comma;
        } else if (ch == ';') {
            glyph = semicolon;
        } else if (ch == '=') {
            glyph = equals;
        } else if (ch == '+') {
            glyph = plus;
        } else if (ch == '_') {
            glyph = underscore;

        } else if (ch == '@') {
            glyph = at_sign;
        } else if (ch == '#') {
            glyph = hash;
        } else if (ch == '$') {
            glyph = dollar;
        } else if (ch == '%') {
            glyph = percent;
        } else if (ch == '&') {
            glyph = ampersand;
        } else if (ch == '*') {
            glyph = asterisk;
        } else if (ch == '(') {
            glyph = left_paren;
        } else if (ch == ')') {
            glyph = right_paren;
        } else if (ch == '[') {
            glyph = left_bracket;
        } else if (ch == ']') {
            glyph = right_bracket;
        } else if (ch == '\\') {
            glyph = backslash;
        } else if (ch == '{') {
            glyph = left_brace;
        } else if (ch == '}') {
            glyph = right_brace;
        } else if (ch == '<') {
            glyph = less_than;
        } else if (ch == '>') {
            glyph = greater_than;
        } else if (ch == '~') {
            glyph = tilde;
        } else if (ch == '^') {
            glyph = caret;
        } else if (ch == '|') {
            glyph = pipe;
        } else if (ch == '\'') {
            glyph = apostrophe;
        } else if (ch == '"') {
            glyph = quotation;
        } else if (ch == '?') {
            glyph = question;

        } else {
            x += 6;
            continue;
        }

        for (row = 0; row < 7; row++) {
            int col = 0;

            while (col < 5) {
                int run_start;

                if (!(glyph[row] & (0x10 >> col))) {
                    col++;
                    continue;
                }

                run_start = col++;
                while (col < 5 && (glyph[row] & (0x10 >> col)))
                    col++;

                q = draw_clear(
                    q, 0, x + run_start, y + row,
                    col - run_start, 1, r, g, b
                );
            }
        }

        if (cedilla) {
            /*
             * Cedilha pequena centralizada abaixo da letra C.
             * A fonte tem 7 pixels de altura; desenhamos a marca
             * nas linhas 7 e 8.
             */
            q = draw_clear(q, 0, x + 2, y + 7, 2, 1, r, g, b);
            q = draw_clear(q, 0, x + 3, y + 8, 1, 1, r, g, b);
        }

        x += 6;
    }

    return q;
}


static void wait_pad_ready(void)
{
    int state;
    do {
        state = padGetState(PAD_PORT, PAD_SLOT);
        if (state != PAD_STATE_STABLE &&
            state != PAD_STATE_FINDCTP1)
            DelayThread(10000);
    } while (state != PAD_STATE_STABLE &&
             state != PAD_STATE_FINDCTP1);
}

static int initialize_pad(void)
{
    int ret;

    sceSifInitRpc(0);

    ret = SifLoadModule("rom0:SIO2MAN", 0, NULL);
    if (ret < 0) return -1;

    ret = SifLoadModule("rom0:PADMAN", 0, NULL);
    if (ret < 0) return -1;

    if (padInit(0) != 1) return -1;
    if (padPortOpen(PAD_PORT, PAD_SLOT, pad_buffer) == 0)
        return -1;

    wait_pad_ready();

    padSetMainMode(PAD_PORT, PAD_SLOT,
                   PAD_MMODE_DUALSHOCK, PAD_MMODE_LOCK);
    wait_pad_ready();

    return 0;
}

static int initialize_graphics(void)
{
    qword_t *q;

    dma_channel_initialize(DMA_CHANNEL_GIF, NULL, 0);
    dma_channel_fast_waits(DMA_CHANNEL_GIF);

    packet = packet_init(8192, PACKET_NORMAL);
    if (!packet) return -1;

    frame.width = SCREEN_W;
    frame.height = SCREEN_H;
    frame.psm = GS_PSM_32;
    frame.mask = 0;

    frame.address = graph_vram_allocate(
        SCREEN_W, SCREEN_H, GS_PSM_32, GRAPH_ALIGN_PAGE
    );

    if (frame.address < 0) return -1;

    z.enable = 0;
    z.address = 0;
    z.mask = 0;
    z.zsm = 0;

    graph_initialize(frame.address, frame.width, frame.height,
                     frame.psm, 0, 0);

    q = packet->data;
    q = draw_setup_environment(q, 0, &frame, &z);
    q = draw_primitive_xyoffset(q, 0, 2048 - 320, 2048 - 224);
    q = draw_finish(q);

    dma_channel_send_normal(DMA_CHANNEL_GIF, packet->data,
                            q - packet->data, 0, 0);
    dma_wait_fast();

    return 0;
}

static void append_char(char ch)
{
    if (text_length >= TEXT_MAX - 1) {
        memmove(typed_text, typed_text + 1, TEXT_MAX - 2);
        text_length = TEXT_MAX - 2;
    }

    typed_text[text_length++] = ch;
    typed_text[text_length] = '\0';
}

static void press_key(int index)
{
    if (index < 48) {
        char ch = key_labels[index][0];

        if (ch >= 'a' && ch <= 'z' &&
            (keyboard_caps ^ keyboard_shift))
            ch = (char)(ch - 'a' + 'A');

        if (keyboard_shift) keyboard_shift = 0;
        append_char(ch);
        return;
    }

    switch (index) {
        case 48:
            keyboard_caps = !keyboard_caps;
            break;

        case 49:
            keyboard_shift = !keyboard_shift;
            break;

        case 50:
            keyboard_ctrl = !keyboard_ctrl;
            break;

        case 51:
            keyboard_alt = !keyboard_alt;
            break;

        case 52:
            keyboard_win = !keyboard_win;
            break;

        case 53:
            append_char(' ');
            append_char(' ');
            append_char(' ');
            append_char(' ');
            break;

        case 54:
            append_char(' ');
            if (keyboard_shift) keyboard_shift = 0;
            break;

        case 55:
            if (text_length > 0) {
                typed_text[--text_length] = '\0';
            }
            break;

        case 56:
            enter_pressed = 1;
            break;
    }
}

static void move_selection(int dx, int dy)
{
    int row, col, new_row, new_col;

    for (row = 0; row < 5; row++) {
        if (keyboard_selection >= row_start[row] &&
            keyboard_selection < row_start[row] + row_count[row])
            break;
    }

    if (row >= 5) return;

    col = keyboard_selection - row_start[row];
    new_row = row + dy;

    if (new_row < 0) new_row = 0;
    if (new_row > 4) new_row = 4;

    new_col = col + dx;
    if (new_col < 0) new_col = 0;
    if (new_col >= row_count[new_row])
        new_col = row_count[new_row] - 1;

    keyboard_selection = row_start[new_row] + new_col;
}

static qword_t *draw_panel(qword_t *q, int x, int y,
                           int w, int h)
{
    q = draw_clear(q, 0, x, y, w, h, 10, 27, 46);
    q = draw_clear(q, 0, x + 2, y + 2, w - 4, h - 4,
                   17, 43, 66);
    q = draw_clear(q, 0, x + 5, y + 5, w - 10, 2,
                   86, 160, 194);
    q = draw_clear(q, 0, x + 5, y + h - 7, w - 10, 1,
                   50, 102, 137);
    q = draw_clear(q, 0, x + 3, y + 3, 1, h - 6,
                   74, 133, 166);
    q = draw_clear(q, 0, x + w - 4, y + 3, 1, h - 6,
                   38, 86, 120);
    return q;
}


static qword_t *draw_keyboard_panel(qword_t *q, int x, int y,
                                    int w, int h)
{
    static const int outer_inset[12] = {
        12, 8, 7, 6, 5, 4, 3, 3, 2, 1, 1, 0
    };

    static const int inner_inset[10] = {
        10, 6, 5, 4, 3, 2, 2, 1, 1, 0
    };

    int row;
    int inset;

    /* Moldura externa com cantos arredondados. */
    for (row = 0; row < h; row++) {
        inset = 0;

        if (row < 12)
            inset = outer_inset[row];
        else if (row >= h - 12)
            inset = outer_inset[h - 1 - row];

        q = draw_clear(q, 0, x + inset, y + row,
                       w - inset * 2, 1, 10, 27, 46);
    }

    /* Interior também arredondado, sem cobrir os cantos. */
    for (row = 0; row < h - 4; row++) {
        inset = 0;

        if (row < 10)
            inset = inner_inset[row];
        else if (row >= h - 14)
            inset = inner_inset[h - 5 - row];

        q = draw_clear(q, 0, x + 2 + inset, y + 2 + row,
                       w - 4 - inset * 2, 1, 17, 43, 66);
    }

    /* Reflexos e detalhes da moldura. */
    q = draw_clear(q, 0, x + 12, y + 5, w - 24, 2,
                   86, 160, 194);

    q = draw_clear(q, 0, x + 12, y + h - 7, w - 24, 1,
                   50, 102, 137);

    q = draw_clear(q, 0, x + 3, y + 12, 1, h - 24,
                   74, 133, 166);

    q = draw_clear(q, 0, x + w - 4, y + 12, 1, h - 24,
                   38, 86, 120);

    return q;
}

static qword_t *draw_key(qword_t *q, int x, int y,
                         int w, int h, const char *label,
                         int selected, int active)
{
    int i, label_width = 0;
    int tx, ty;
    int r, g, b;

    for (i = 0; label[i]; i++)
        label_width += 6;

    tx = x + (w - label_width) / 2;
    ty = y + (h - 7) / 2;

    r = selected ? 105 : (active ? 90 : 235);
    g = selected ? 225 : (active ? 210 : 245);
    b = 255;

    /* Preenchimento interno arredondado somente na selecao. */
    if (selected) {
        q = draw_clear(q, 0, x + 3, y + 2, w - 6, 1,
                       12, 76, 112);
        q = draw_clear(q, 0, x + 2, y + 3, w - 4, h - 6,
                       12, 76, 112);
        q = draw_clear(q, 0, x + 3, y + h - 3, w - 6, 1,
                       12, 76, 112);
    }

    /* Contorno com curvas de raio aproximado de 4 pixels. */
    q = draw_clear(q, 0, x + 4, y, w - 8, 1, r, g, b);
    q = draw_clear(q, 0, x + 2, y + 1, w - 4, 1, r, g, b);
    q = draw_clear(q, 0, x + 1, y + 2, w - 2, 1, r, g, b);

    q = draw_clear(q, 0, x, y + 3, 1, h - 6, r, g, b);
    q = draw_clear(q, 0, x + w - 1, y + 3, 1, h - 6, r, g, b);

    q = draw_clear(q, 0, x + 1, y + h - 3, w - 2, 1, r, g, b);
    q = draw_clear(q, 0, x + 2, y + h - 2, w - 4, 1, r, g, b);
    q = draw_clear(q, 0, x + 4, y + h - 1, w - 8, 1, r, g, b);

    if (label_width > w - 4)
        tx = x + 2;

    q = keyboard_print_small_text(
        q, label, tx, ty, 255, 255, 255
    );

    return q;
}

static void draw_screen(void)
{
    qword_t *q = packet->data;
    int i, row, col;

    q = draw_setup_environment(q, 0, &frame, &z);

    q = draw_clear(q, 0, 0, 0, SCREEN_W, SCREEN_H,
                   5, 13, 25);

    /* Brilho ambiental de fundo. */
    q = draw_clear(q, 0, 0, 0, SCREEN_W, 3, 17, 67, 91);
    q = draw_clear(q, 0, 0, SCREEN_H - 3, SCREEN_W, 3,
                   12, 45, 68);

    /* Cabecalho. */
    q = keyboard_print_small_text(q, "VIRTUAL KEYBOARD",
                                  30, 22, 180, 225, 245);
    q = keyboard_print_small_text(q, "PS2 GAME STREAM",
                                  30, 36, 92, 166, 196);

    /* Area de texto. */
    q = draw_panel(q, 24, 62, 592, 158);
    q = keyboard_print_small_text(q, "TEXTO DIGITADO",
                                  42, 78, 117, 202, 229);

    q = draw_clear(q, 0, 40, 96, 560, 2,
                   47, 105, 137);

    if (text_length > 0)
        q = keyboard_print_small_text(q, typed_text,
                                      44, 116, 239, 246, 255);
    else
        q = keyboard_print_small_text(q, "PRESSIONE X PARA DIGITAR",
                                      44, 116, 105, 143, 164);

    if (enter_pressed)
        q = keyboard_print_small_text(q, "ENTER PRESSIONADO",
                                      44, 145, 80, 220, 170);

    /* Teclado de vidro. */
    q = draw_keyboard_panel(q, 24, 232, 592, 190);
    q = keyboard_print_small_text(q, "TECLADO",
                                  40, 240, 117, 202, 229);

    for (row = 0; row < 4; row++) {
        int y = 257 + row * 29;

        for (col = 0; col < 12; col++) {
            int index = row_start[row] + col;
            int x = 43 + col * 46;
            char label[2];

            label[0] = key_labels[index][0];
            label[1] = '\0';

            if (label[0] >= 'a' && label[0] <= 'z' &&
                (keyboard_caps ^ keyboard_shift))
                label[0] = (char)(label[0] - 'a' + 'A');

            q = draw_key(q, x, y, 42, 23, label,
                         keyboard_selection == index, 0);
        }
    }

    /* Fileira de nove teclas especiais. */
    {
        for (i = 0; i < 9; i++) {
            int index = 48 + i;
            int x = 34 + i * 64;
            int active =
                (i == 0 && keyboard_caps) ||
                (i == 1 && keyboard_shift) ||
                (i == 2 && keyboard_ctrl) ||
                (i == 3 && keyboard_alt) ||
                (i == 4 && keyboard_win);

            q = draw_key(q, x, 376, 62, 27,
                         special_labels[i],
                         keyboard_selection == index, active);
        }
    }

    q = keyboard_print_small_text(q, "DIRECIONAL: MOVER",
                                  34, 429, 100, 165, 190);
    q = keyboard_print_small_text(q, "X: SELECIONAR",
                                  260, 429, 100, 210, 235);
    q = keyboard_print_small_text(q, "O: APAGAR",
                                  470, 429, 100, 165, 190);

    q = draw_finish(q);

    dma_channel_send_normal(DMA_CHANNEL_GIF, packet->data,
                            q - packet->data, 0, 0);

    draw_wait_finish();
    graph_wait_vsync();
}

int main(void)
{
    struct padButtonStatus buttons;
    u32 old_pad = 0;
    u32 current_pad;
    u32 new_pad;

    printf("TECLADO VIRTUAL - TESTE INDEPENDENTE\n");

    if (initialize_pad() < 0) {
        printf("Falha ao inicializar controle.\n");
        SleepThread();
    }

    if (initialize_graphics() < 0) {
        printf("Falha ao inicializar graficos.\n");
        SleepThread();
    }

    typed_text[0] = '\0';

    while (1) {
        int state = padGetState(PAD_PORT, PAD_SLOT);

        if ((state == PAD_STATE_STABLE ||
             state == PAD_STATE_FINDCTP1) &&
            padRead(PAD_PORT, PAD_SLOT, &buttons)) {

            current_pad = 0xFFFFu ^ buttons.btns;
            new_pad = current_pad & ~old_pad;
            old_pad = current_pad;

            if (new_pad & PAD_LEFT)  move_selection(-1, 0);
            if (new_pad & PAD_RIGHT) move_selection(1, 0);
            if (new_pad & PAD_UP)    move_selection(0, -1);
            if (new_pad & PAD_DOWN)  move_selection(0, 1);

            if (new_pad & PAD_CROSS) {
                press_key(keyboard_selection);
                enter_pressed = 0;
            }

            if (new_pad & PAD_CIRCLE) {
                if (text_length > 0)
                    typed_text[--text_length] = '\0';
            }
        }

        draw_screen();
    }

    return 0;
}
