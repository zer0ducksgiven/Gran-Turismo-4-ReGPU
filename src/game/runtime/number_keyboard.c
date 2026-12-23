/* GT4's on-screen keyboard (mOSKeyboard) for typing a number. The keyboard has twelve keys a page and four characters a
 * key, one for each of the pad's buttons: a digit is two pages and the right button away. A page that wants a number says
 * so (gt4_keyboard_numbers) before it opens the keyboard, which then has one page, laid out as GT4's own page of digits
 * with the 0 on the key that one leaves empty. Every key has one character; square deletes and triangle is done, on any
 * key. When the player closes it (Start) the page gets a return too, so that the number counts. As the keyboard closes
 * it gets GT4's keys back. */
typedef struct { int len, cap, ref, sel; char text[8]; } Text; /* a string of the game's: its head, then the letters */
typedef struct { int enabled; char *text[4]; int key[4]; } Key;  /* square, cross, circle, triangle: left, below, right, above on the key */
#define I(p, o) (*(int *)((char *)(p) + (o)))
#define P(p, o) (*(void **)((char *)(p) + (o)))
enum { kPages = 0x30, kPage = 0x34, kRow = 0x3C, kCol = 0x44, kKeys = 0x4C, kDelete = 0xFF08, kReturn = 0xFF0D };

static Text texts[12] = { { 1, 7, 1, 0, "1" }, { 1, 7, 1, 0, "2" }, { 1, 7, 1, 0, "3" }, { 2, 7, 1, 0, "BS" },
                          { 1, 7, 1, 0, "4" }, { 1, 7, 1, 0, "5" }, { 1, 7, 1, 0, "6" }, { 1, 7, 1, 0, "0" },
                          { 1, 7, 1, 0, "7" }, { 1, 7, 1, 0, "8" }, { 1, 7, 1, 0, "9" }, { 3, 7, 1, 0, "RET" } };
static Text none = { 0, 7, 1, 0, "" };
static Key keys[12];
static struct { int len, cap, ref, sel; char text[200]; } help = { 0, 199, 1, 0, "" };
static Text tooltip = { 7, 7, 1, 0, "ToolTip" }, tip = { 3, 7, 1, 0, "tip" };
static int wanted, waited, own[4]; /* GT4's keys and where its cursor was, while ours are in; own[0] 0: they are not */

extern int func_002319C0(void *window);                       /* its page */
extern void *func_00326750(unsigned size, int align, const char *name);
extern void func_0026BB40(void *event, void *window, void *target);
extern void func_002A95E0(void *handle, void *event);
extern void func_00250CE0(void *input, void *handle);
extern void func_002AA7B0(void *handle, int flags);
extern int HSymID__GetID(char **name);
extern void func_003069F8(void *widget, void *to, int *name);  /* a widget's child */
extern void func_002556B0(void *handle);                       /* a widget's handle, of none yet */
extern void func_00248FF8(void *handle);                       /* a tooltip's */
extern void func_002550B8(void *handle, int flags);
extern void func_00248BF0(void *handle, int flags);
extern void func_00249EE8(void *tooltip, char **text);

/* The next keyboard is for a number, with this line of help under it. 0: the page has its number, a close is only that. */
void gt4_keyboard_numbers(const char *line)
{
    int n = 0;
    wanted = line != 0, waited = 0;
    for (; line && line[n] && n < 199; n++)
        help.text[n] = line[n];
    help.text[n] = 0, help.len = n;
}
static void say_help(void *keyboard) /* as mOSKeyboard::open sets GT4's */
{
    void *box[4], *line[4];
    char *name = tooltip.text;
    int id = HSymID__GetID(&name);
    func_002556B0(box);
    func_003069F8(P(keyboard, 0x10), box, &id);
    if (box[0])
    {
        func_00248FF8(line);
        name = tip.text, id = HSymID__GetID(&name);
        func_003069F8(box[0], line, &id);
        name = help.text;
        if (line[0])
            func_00249EE8(line[0], &name);
        func_00248BF0(line, 2);
    }
    func_002550B8(box, 2);
}

void gt4_keyboard_opened(void *keyboard, int opened) /* func_00232120, by recomp_patches.txt */
{
    int i, j;
    const int numbers = wanted && opened;
    wanted = 0;
    if (!numbers || own[0])
        return;
    for (i = 0; i < 12; i++)
    {
        const int key = i == 3 ? kDelete : i == 11 ? kReturn : texts[i].text[0];
        keys[i].enabled = 1;
        for (j = 0; j < 4; j++)
            keys[i].text[j] = (j == 1 ? &texts[i] : &none)->text; /* (where GT4 writes its BS and RET) */
        keys[i].key[0] = kDelete, keys[i].key[1] = keys[i].key[2] = key, keys[i].key[3] = kReturn;
    }
    own[0] = I(keyboard, kKeys), own[1] = I(keyboard, kPages), own[2] = I(keyboard, kPage), own[3] = I(keyboard, kRow) << 8 | I(keyboard, kCol);
    I(keyboard, kKeys) = (int)keys, I(keyboard, kPages) = 1, I(keyboard, kPage) = 0, I(keyboard, kRow) = 1, I(keyboard, kCol) = 1;
    waited = 1;
    say_help(keyboard);
}
static void post(void *window, int key) /* a key's press, as ui_keypress.c posts them */
{
    void *handle[4], *made, *input = P(window, 0x10);
    char *event = (char *)func_00326750(0x34, 4, (const char *)0x006997D8u);
    func_0026BB40(event, window, (void *)func_002319C0(window));
    I(event, 0x20) = key, I(event, 0x24) = 0x10;
    I(event, 0x28) = I(event, 0x2C) = I(event, 0x30) = 0;
    I(event, 4) = 0x0066D768;
    made = event;
    func_002A95E0(handle, &made);
    func_00250CE0(input, handle);
    func_002AA7B0(handle, 2);
}
void gt4_keyboard_closed(void *keyboard) /* func_002C6110 */
{
    if (!own[0])
        return;
    I(keyboard, kKeys) = own[0], I(keyboard, kPages) = own[1], I(keyboard, kPage) = own[2], I(keyboard, kRow) = own[3] >> 8, I(keyboard, kCol) = own[3] & 255;
    own[0] = 0;
    if (waited)
        waited = 0, post(P(keyboard, 8), kReturn);
}
