/* Game-style code: compiled for 32-bit pointers, then rewritten by GuestPtr */
typedef unsigned u32;
int printf(const char*, ...);
void* gmalloc(u32 n);
void qsort(void*, unsigned long, unsigned long, int (*)(const void*, const void*));
void* memcpy(void*, const void*, unsigned long);

struct Node { int v; struct Node* next; const char* name; int (*fn)(struct Node*); short s; };
struct Ops { int (*op)(int, int); const char* tag; struct Ops* self; };

static int add(int a, int b) { return a + b; }
static int mul(int a, int b) { return a * b; }
static int sub(int a, int b) { return a - b; }
static const char* names[] = {"zero", "one", "two", "three", "four"};
struct Ops ops[] = {{add, "add", &ops[0]}, {mul, "mul", &ops[1]}, {sub, "sub", &ops[2]}};
struct Ops* opp = &ops[1];
int counter = 3;
int* pcounter = &counter;

static int weigh(struct Node* n) { return n->v * 3 + (n->name ? n->name[0] : 0); }
static int heavier(struct Node* n) { return n->v * 5; }
static int cmp(const void* a, const void* b) { return (*(struct Node* const*)a)->v - (*(struct Node* const*)b)->v; }

static u32 mix(u32 h, u32 v) { return (h ^ v) * 16777619u; }

/* the PS2's own memory: a record laid out at a fixed guest address by the "disc" */
struct Rec { int v; struct Rec* next; };
#define DISC_RECS ((struct Rec*)0x00600000)

int game_main(void)
{
    u32 h = 2166136261u;
    printf("sizes: Node %u Ops %u Rec %u ptr %u\n", (u32)sizeof(struct Node), (u32)sizeof(struct Ops), (u32)sizeof(struct Rec), (u32)sizeof(void*));
    /* 1. a linked list in the guest heap */
    struct Node* head = 0;
    for (int i = 0; i < 200; i++) {
        struct Node* n = gmalloc(sizeof *n);
        n->v = (i * 37) % 101; n->s = (short)i; n->next = head; n->name = names[i % 5]; n->fn = (i & 1) ? weigh : heavier;
        head = n;
    }
    int sum = 0;
    for (struct Node* n = head; n; n = n->next) sum += n->fn(n);
    h = mix(h, sum); printf("list sum %d\n", sum);
    /* 2. reverse it */
    struct Node *prev = 0, *cur = head;
    while (cur) { struct Node* nx = cur->next; cur->next = prev; prev = cur; cur = nx; }
    head = prev;
    h = mix(h, head->v); h = mix(h, head->next->s); printf("reversed first %d second %d\n", head->v, head->next->s);
    /* 3. an array of pointers sorted by the host's qsort with a game comparator */
    struct Node** arr = gmalloc(200 * sizeof *arr);
    int k = 0;
    for (struct Node* n = head; n; n = n->next) arr[k++] = n;
    qsort(arr, 200, sizeof *arr, cmp);
    for (int i = 0; i < 200; i += 23) h = mix(h, arr[i]->v * 1000 + arr[i]->s);
    printf("sorted %d %d %d\n", arr[0]->v, arr[100]->v, arr[199]->v);
    /* 4. tables of function and string pointers in initialised data */
    int acc = 1;
    for (int i = 0; i < 3; i++) acc = ops[i].self->op(acc + 2, 3) + ops[i].tag[0];
    acc += opp->op(2, 21) + *pcounter;
    h = mix(h, acc); printf("ops %d (%s)\n", acc, opp->tag);
    /* 5. pointers through integers, differences and null */
    u32 u = (u32)head; struct Node* back = (struct Node*)u;
    int ok = back == head && (struct Node*)0 == (struct Node*)(u32)0 && !arr[0]->next == !arr[0]->next;
    int diff = (int)((char*)&arr[150] - (char*)&arr[50]);
    h = mix(h, ok * 100 + diff); printf("roundtrip %d diff %d\n", ok, diff);
    /* 6. a local whose address is kept in a guest structure */
    int local = 41;
    struct Node tmp; tmp.name = (const char*)&local; tmp.next = 0;
    struct Node copy; memcpy(&copy, &tmp, sizeof copy);
    *(int*)copy.name += 1;
    h = mix(h, local); printf("local %d\n", local);
    return (int)h;
}

/* the raw-layout check: only meaningful with 4-byte pointers in memory */
int disc_walk(void)
{
    int s = 0, n = 0;
    for (struct Rec* r = DISC_RECS; r; r = r->next) { s += r->v; n++; }
    printf("disc records %d sum %d\n", n, s);
    return s;
}
