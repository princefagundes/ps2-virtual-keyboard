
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


#define MAX_KEYS 110

#define ACT_CHAR  0
#define ACT_CAPS  1
#define ACT_SHIFT 2
#define ACT_CTRL  3
#define ACT_ALT   4
#define ACT_WIN   5
#define ACT_TAB   6
#define ACT_SPACE 7
#define ACT_BKSP  8
#define ACT_ENTER 9
#define ACT_NONE  10

typedef struct {
    int x, y, w, h;
    const char *label;
    char normal;
    char shifted;
    int action;
} VirtualKey;

static VirtualKey keys[MAX_KEYS];
static int key_count = 0;
static char function_labels[12][4];
static char qwerty_labels[10][2];
static char asdf_labels[9][2];
static char zxcv_labels[7][2];


static int add_key(int x, int y, int w, int h,
                   const char *label, char normal,
                   char shifted, int action)
{
    int i = key_count;

    if (key_count >= MAX_KEYS)
        return -1;

    keys[i].x = x;
    keys[i].y = y;
    keys[i].w = w;
    keys[i].h = h;
    keys[i].label = label;
    keys[i].normal = normal;
    keys[i].shifted = shifted;
    keys[i].action = action;

    key_count++;
    return i;
}

static void initialize_keyboard_layout(void)
{
    int i;
    int x;

    key_count = 0;

    /* Fileira de funcao. */
    x = 27;
    add_key(x, 151, 27, 20, "ESC", 0, 0, ACT_NONE);
    x += 31;

    for (i = 1; i <= 12; i++) {
        char *label = function_labels[i - 1];

        label[0] = 'F';
        if (i >= 10) {
            label[1] = (char)('0' + i / 10);
            label[2] = (char)('0' + i % 10);
            label[3] = '\0';
        } else {
            label[1] = (char)('0' + i);
            label[2] = '\0';
        }

        add_key(x, 151, 24, 20, label, 0, 0, ACT_NONE);
        x += 26;
    }

    /* Numeros e simbolos. */
    {
        const char *labels[12] = {
            "'","1","2","3","4","5","6","7","8","9","0","-"
        };
        const char normal[12] = {
            '\'','1','2','3','4','5','6','7','8','9','0','-'
        };
        const char shifted[12] = {
            '"','!','@','#','$','%','^','&','*','(',')','_'
        };

        x = 27;
        for (i = 0; i < 12; i++) {
            add_key(x, 173, 25, 20, labels[i],
                    normal[i], shifted[i], ACT_CHAR);
            x += 28;
        }
        add_key(x, 173, 43, 20, "BS", 0, 0, ACT_BKSP);
    }

    /* Fileira QWERTY. */
    x = 27;
    add_key(x, 195, 34, 20, "TAB", 0, 0, ACT_TAB);
    x += 37;

    {
        const char *labels = "qwertyuiop";
        for (i = 0; i < 10; i++) {
            char ch = labels[i];
            qwerty_labels[i][0] = ch;
            qwerty_labels[i][1] = 0;
            add_key(x, 195, 25, 20, qwerty_labels[i],
                    ch, (char)(ch - 'a' + 'A'), ACT_CHAR);
            x += 28;
        }
    }

    add_key(x, 195, 25, 20, "[", '[', '{', ACT_CHAR);
    x += 28;
    add_key(x, 195, 25, 20, "]", ']', '}', ACT_CHAR);
    x += 28;
    add_key(x, 195, 25, 20, "\\", '\\', '|', ACT_CHAR);

    /* Fileira ASDF. */
    x = 27;
    add_key(x, 217, 39, 20, "CAPS", 0, 0, ACT_CAPS);
    x += 42;

    {
        const char *labels = "asdfghjkl";
        for (i = 0; i < 9; i++) {
            char ch = labels[i];
            asdf_labels[i][0] = ch;
            asdf_labels[i][1] = 0;
            add_key(x, 217, 25, 20, asdf_labels[i],
                    ch, (char)(ch - 'a' + 'A'), ACT_CHAR);
            x += 28;
        }
    }

    add_key(x, 217, 25, 20, ";", ';', ':', ACT_CHAR);
    x += 28;
    add_key(x, 217, 25, 20, "'", '\'', '"', ACT_CHAR);
    x += 28;
    add_key(x, 217, 40, 20, "ENTER", 0, 0, ACT_ENTER);

    /* Fileira SHIFT. */
    x = 27;
    add_key(x, 239, 48, 20, "SHIFT", 0, 0, ACT_SHIFT);
    x += 51;

    {
        const char *labels = "zxcvbnm";
        for (i = 0; i < 7; i++) {
            char ch = labels[i];
            zxcv_labels[i][0] = ch;
            zxcv_labels[i][1] = 0;
            add_key(x, 239, 25, 20, zxcv_labels[i],
                    ch, (char)(ch - 'a' + 'A'), ACT_CHAR);
            x += 28;
        }
    }

    add_key(x, 239, 25, 20, ",", ',', '<', ACT_CHAR);
    x += 28;
    add_key(x, 239, 25, 20, ".", '.', '>', ACT_CHAR);
    x += 28;
    add_key(x, 239, 25, 20, "/", '/', '?', ACT_CHAR);
    x += 28;
    add_key(x, 239, 48, 20, "SHIFT", 0, 0, ACT_SHIFT);

    /* Fileira inferior. */
    x = 27;
    add_key(x, 261, 34, 20, "CTRL", 0, 0, ACT_CTRL);
    x += 37;
    add_key(x, 261, 30, 20, "WIN", 0, 0, ACT_WIN);
    x += 33;
    add_key(x, 261, 30, 20, "ALT", 0, 0, ACT_ALT);
    x += 33;
    add_key(x, 261, 135, 20, "SPACE", ' ', ' ', ACT_SPACE);
    x += 138;
    add_key(x, 261, 30, 20, "ALT", 0, 0, ACT_ALT);
    x += 33;
    add_key(x, 261, 30, 20, "MENU", 0, 0, ACT_NONE);
    x += 33;
    add_key(x, 261, 34, 20, "CTRL", 0, 0, ACT_CTRL);

    /* Teclas especiais acima do bloco de navegacao. */
    add_key(430, 151, 29, 20, "PRTSC", 0, 0, ACT_NONE);
    add_key(462, 151, 29, 20, "SCRLK", 0, 0, ACT_NONE);
    add_key(494, 151, 29, 20, "PAUSE", 0, 0, ACT_NONE);

    /* Bloco de navegacao. */
    add_key(430, 173, 29, 20, "INS", 0, 0, ACT_NONE);
    add_key(462, 173, 29, 20, "HOME", 0, 0, ACT_NONE);
    add_key(430, 195, 29, 20, "DEL", 0, 0, ACT_BKSP);
    add_key(462, 195, 29, 20, "END", 0, 0, ACT_NONE);
    add_key(494, 173, 29, 20, "PGUP", 0, 0, ACT_NONE);
    add_key(494, 195, 29, 20, "PGDN", 0, 0, ACT_NONE);

    /* Setas direcionais. */
    add_key(462, 239, 29, 20, "^", 0, 0, ACT_NONE);
    add_key(430, 261, 29, 20, "<", 0, 0, ACT_NONE);
    add_key(462, 261, 29, 20, "v", 0, 0, ACT_NONE);
    add_key(494, 261, 29, 20, ">", 0, 0, ACT_NONE);

    /* Teclado numerico. */
    add_key(526, 173, 22, 20, "NUM", 0, 0, ACT_NONE);
    add_key(551, 173, 22, 20, "/", '/', '/', ACT_CHAR);
    add_key(576, 173, 22, 20, "*", '*', '*', ACT_CHAR);
    add_key(601, 173, 22, 20, "-", '-', '-', ACT_CHAR);

    add_key(526, 195, 22, 20, "7", '7', '7', ACT_CHAR);
    add_key(551, 195, 22, 20, "8", '8', '8', ACT_CHAR);
    add_key(576, 195, 22, 20, "9", '9', '9', ACT_CHAR);
    add_key(601, 195, 22, 46, "+", '+', '+', ACT_CHAR);

    add_key(526, 217, 22, 20, "4", '4', '4', ACT_CHAR);
    add_key(551, 217, 22, 20, "5", '5', '5', ACT_CHAR);
    add_key(576, 217, 22, 20, "6", '6', '6', ACT_CHAR);

    add_key(526, 239, 22, 20, "1", '1', '1', ACT_CHAR);
    add_key(551, 239, 22, 20, "2", '2', '2', ACT_CHAR);
    add_key(576, 239, 22, 20, "3", '3', '3', ACT_CHAR);
    add_key(601, 239, 22, 46, "ENT", 0, 0, ACT_ENTER);

    add_key(526, 261, 47, 20, "0", '0', '0', ACT_CHAR);
    add_key(576, 261, 22, 20, ".", '.', '.', ACT_CHAR);

    /* Desce o teclado inteiro sem alterar o espacamento das teclas. */
    for (i = 0; i < key_count; i++)
        keys[i].y += 110;
}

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
    VirtualKey *key;

    if (index < 0 || index >= key_count)
        return;

    key = &keys[index];

    switch (key->action) {
        case ACT_CHAR:
            {
                char ch = key->normal;

                if (keyboard_shift && key->shifted)
                    ch = key->shifted;
                else if (ch >= 'a' && ch <= 'z' &&
                         keyboard_caps)
                    ch = (char)(ch - 'a' + 'A');

                append_char(ch);
                if (keyboard_shift)
                    keyboard_shift = 0;
            }
            break;

        case ACT_CAPS:
            keyboard_caps = !keyboard_caps;
            break;

        case ACT_SHIFT:
            keyboard_shift = !keyboard_shift;
            break;

        case ACT_CTRL:
            keyboard_ctrl = !keyboard_ctrl;
            break;

        case ACT_ALT:
            keyboard_alt = !keyboard_alt;
            break;

        case ACT_WIN:
            keyboard_win = !keyboard_win;
            break;

        case ACT_TAB:
            append_char(' ');
            append_char(' ');
            append_char(' ');
            append_char(' ');
            break;

        case ACT_SPACE:
            append_char(' ');
            if (keyboard_shift)
                keyboard_shift = 0;
            break;

        case ACT_BKSP:
            if (text_length > 0)
                typed_text[--text_length] = '\0';
            break;

        case ACT_ENTER:
            enter_pressed = 1;
            break;

        default:
            break;
    }
}

static void move_selection(int dx, int dy)
{
    int i;
    int current_x;
    int current_y;
    int best = -1;
    int best_score = 0x7fffffff;

    if (keyboard_selection < 0 ||
        keyboard_selection >= key_count)
        return;

    current_x = keys[keyboard_selection].x +
                keys[keyboard_selection].w / 2;
    current_y = keys[keyboard_selection].y;

    for (i = 0; i < key_count; i++) {
        int cx, cy;
        int primary, secondary;
        int score;

        if (i == keyboard_selection)
            continue;

        cx = keys[i].x + keys[i].w / 2;
        cy = keys[i].y;

        if (dx != 0) {
            /* Esquerda e direita: somente na mesma fileira. */
            if (cy != current_y)
                continue;

            if (dx < 0 && cx >= current_x)
                continue;

            if (dx > 0 && cx <= current_x)
                continue;

            primary = abs(cx - current_x);
            score = primary;
        } else {
            /* Cima e baixo: procura a fileira vizinha. */
            if (dy < 0 && cy >= current_y)
                continue;

            if (dy > 0 && cy <= current_y)
                continue;

            primary = abs(cy - current_y);
            secondary = abs(cx - current_x);

            score = primary * 1000 + secondary;
        }

        if (score < best_score) {
            best_score = score;
            best = i;
        }
    }

    if (best >= 0)
        keyboard_selection = best;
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
    static const int corner_inset[12] = {
        12, 8, 7, 6, 5, 4, 3, 3, 2, 1, 1, 0
    };

    int row;
    int inset;

    /* Linha branca superior e inferior. */
    q = draw_clear(q, 0, x + 12, y, w - 24, 1,
                   225, 240, 255);

    q = draw_clear(q, 0, x + 12, y + h - 1, w - 24, 1,
                   225, 240, 255);

    /* Laterais com cantos arredondados. */
    for (row = 1; row < h - 1; row++) {
        inset = 0;

        if (row < 12)
            inset = corner_inset[row];
        else if (row >= h - 12)
            inset = corner_inset[h - 1 - row];

        q = draw_clear(q, 0, x + inset, y + row, 1, 1,
                       225, 240, 255);

        q = draw_clear(q, 0, x + w - inset - 1, y + row, 1, 1,
                       225, 240, 255);
    }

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

    /*
     * Legendas compactas em duas linhas para as teclas especiais.
     * Mantem a fonte original e centraliza cada linha.
     */
    if (strcmp(label, "PRTSC") == 0) {
        q = keyboard_print_small_text(
            q, "PRT", x + (w - 18) / 2, y + 3, 255, 255, 255
        );
        q = keyboard_print_small_text(
            q, "SYS", x + (w - 18) / 2, y + 11, 255, 255, 255
        );
    } else if (strcmp(label, "SCRLK") == 0) {
        q = keyboard_print_small_text(
            q, "SCR", x + (w - 18) / 2, y + 3, 255, 255, 255
        );
        q = keyboard_print_small_text(
            q, "LCK", x + (w - 18) / 2, y + 11, 255, 255, 255
        );
    } else if (strcmp(label, "PAUSE") == 0) {
        q = keyboard_print_small_text(
            q, "PAU", x + (w - 18) / 2, y + 3, 255, 255, 255
        );
        q = keyboard_print_small_text(
            q, "BRK", x + (w - 18) / 2, y + 11, 255, 255, 255
        );
    } else {
        if (label_width > w - 4)
            tx = x + 2;

        q = keyboard_print_small_text(
            q, label, tx, ty, 255, 255, 255
        );
    }

    return q;
}


static void draw_screen(void)
{
    qword_t *q = packet->data;
    int i;

    q = draw_setup_environment(q, 0, &frame, &z);

    q = draw_clear(q, 0, 0, 0, SCREEN_W, SCREEN_H,
                   5, 13, 25);

    /* Brilho ambiental. */
    q = draw_clear(q, 0, 0, 0, SCREEN_W, 3,
                   17, 67, 91);
    q = draw_clear(q, 0, 0, SCREEN_H - 3, SCREEN_W, 3,
                   12, 45, 68);

    /* Cabecalho. */
    q = keyboard_print_small_text(q, "VIRTUAL KEYBOARD",
                                  25, 15, 180, 225, 245);

    /* Area compacta de texto. */
    q = draw_panel(q, 24, 46, 592, 145);
    q = keyboard_print_small_text(q, "TEXTO DIGITADO",
                                  40, 68, 117, 202, 229);

    q = draw_clear(q, 0, 39, 76, 562, 1,
                   47, 105, 137);

    if (text_length > 0)
        q = keyboard_print_small_text(q, typed_text,
                                      41, 91, 239, 246, 255);
    else
        q = keyboard_print_small_text(q, "PRESSIONE X PARA DIGITAR",
                                      41, 91, 105, 143, 164);

    if (enter_pressed)
        q = keyboard_print_small_text(q, "ENTER",
                                      530, 53, 80, 220, 170);

    /* Grande painel Liquid Glass. */
    q = draw_keyboard_panel(q, 20, 240, 610, 174);

    q = keyboard_print_small_text(q, "TECLADO COMPLETO",
                                  29, 244, 117, 202, 229);


    /* Desenho de todas as teclas. */
    for (i = 0; i < key_count; i++) {
        const char *label = keys[i].label;
        char display[8];
        int active = 0;

        if (keys[i].action == ACT_CHAR &&
            keys[i].normal >= 'a' &&
            keys[i].normal <= 'z' &&
            (keyboard_caps ^ keyboard_shift)) {
            display[0] =
                (char)(keys[i].normal - 'a' + 'A');
            display[1] = '\0';
            label = display;
        }

        if (keys[i].action == ACT_CAPS)
            active = keyboard_caps;
        else if (keys[i].action == ACT_SHIFT)
            active = keyboard_shift;
        else if (keys[i].action == ACT_CTRL)
            active = keyboard_ctrl;
        else if (keys[i].action == ACT_ALT)
            active = keyboard_alt;
        else if (keys[i].action == ACT_WIN)
            active = keyboard_win;

        q = draw_key(q,
                     keys[i].x, keys[i].y,
                     keys[i].w, keys[i].h,
                     label,
                     keyboard_selection == i,
                     active);
    }

    /* Rodape. */
    q = keyboard_print_small_text(q, "DIRECIONAL: MOVER",
                                  29, 429, 100, 165, 190);
    q = keyboard_print_small_text(q, "X: SELECIONAR",
                                  260, 429, 100, 210, 235);
    q = keyboard_print_small_text(q, "O: APAGAR",
                                  490, 429, 100, 165, 190);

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
    initialize_keyboard_layout();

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
