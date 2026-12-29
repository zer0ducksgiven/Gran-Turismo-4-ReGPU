/* pointer-chasing benchmark: game-style structs walked many times */
struct B { struct B* next; int v; struct B* other; float f; };
void* gmalloc(unsigned n);
static struct B* nodes;
void bench_setup(int n)
{
    nodes = gmalloc(n * sizeof *nodes);
    unsigned x = 12345;
    for (int i = 0; i < n; i++) {
        x = x * 1103515245u + 12345u;
        nodes[i].next = &nodes[(i + 1) % n]; nodes[i].v = i; nodes[i].other = &nodes[x % n]; nodes[i].f = (float)i;
    }
}
int bench_walk(int rounds)
{
    int s = 0; float f = 0;
    for (int r = 0; r < rounds; r++)
        for (struct B* b = nodes; ; ) { s += b->v + b->other->v; f += b->other->f; b->other->v ^= 1; b = b->next; if (b == nodes) break; }
    return s + (int)f;
}
