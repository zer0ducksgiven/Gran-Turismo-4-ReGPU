/* compiler: ee-gcc2.96-no-strict-aliasing */
/* Binds a database table to its file header, as upstream's.
 *
 * GT4 port: a packed table with no rows ends after the header of its index: ARCADEINFO_TUNED.dbt is 32 bytes, and says its
 * index is 520. Where the strings would start is then 488 bytes past the file, and reading their size there crashed the game
 * as it started whenever the file was in the heap's last block, with no memory after it (the PS2 has more RAM there). Rows
 * alone use the index and the strings, so without rows they are left out. */
struct Entry { int key; int value; };

struct Header {
    int magic;
    unsigned short flags;
    unsigned short pad6;
    int count;
    int padC;
    Entry entries[1];
};

struct Chunk { int size; };

struct Table {
    Header *header;
    int unk4;
    Entry *entries;
    Chunk *index;
    char *indexData;
    char *indexEnd;
    Chunk *strings;
    char *stringData;
    char *end;
};

extern "C" void func_004490F8(Table *self, Header *h) {
    Entry *e = h->entries;
    self->header = h;
    int n = h->count;
    self->entries = e;
    if ((h->flags & 1) && n > 0) {
        char *p = (char *)(e + n);
        self->index = (Chunk *)p;
        self->indexData = p + 8;
        self->indexEnd = p + 0x208;
        Chunk *s = (Chunk *)(p + self->index->size);
        self->strings = s;
        self->stringData = (char *)s + 8;
        self->end = (char *)s + s->size;
    } else {
        self->end = (char *)(e + n);
    }
}
