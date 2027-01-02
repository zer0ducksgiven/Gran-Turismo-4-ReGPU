/* compiler: ee-gcc2.96-no-strict-aliasing */
struct Entry { const char *name; int x; };
struct Node;
extern Entry D_006238C0[];
extern Node *D_00623998;
extern void *D_0062399C;
extern int D_006239A0;
extern char D_00846640[];
extern char D_006AB3D8[], D_006AB3E0[], D_006AB3E8[];
extern "C" void *func_004624F0(...);
extern "C" void func_0057DA20(char *,const char *,...);
extern "C" int func_004AE230(void *,const char *,int);
extern "C" void func_00460488(Node *,void (*)(void *),int);
extern "C" unsigned long long func_00485BA0(const char *);
extern "C" int func_004859F0(void *, long long, long long);
extern "C" void *func_004AC430(int,int);
extern "C" int gt4_mp3_count(void);
extern "C" const char *gt4_mp3_text(int song, int field);
extern "C" void *gt4_mp3_block; /* func_0045FF00.cpp frees it with the table */
void *gt4_mp3_block;
/* GT4 port: your own songs (src/hal/mp3_music.cpp) join the Jukebox's Library, the table's third list. Each
   entry is the game's { id, file, title, artist, genre, word }; the list moves to a block from the game's heap
   holding the game's 65 entries (97 with the European disc's music), then one per song and its text. A Jukebox
   list has room for 128: songs past that stay out. */
static void gt4_add_mp3(Node *node) {
 struct Song { const char *s[5]; int w; };
 struct List { Song *songs; unsigned count; };
 int n = gt4_mp3_count();
 int *w = (int *)node;
 if (n <= 0 || w[3] < 3) return;
 List *library = (List *)(w + 5) + 2;
 if (n > 128 - (int)library->count) n = 128 - (int)library->count;
 if (n <= 0) return;
 unsigned text = 0;
 for (int i = 0; i < n; i++)
  for (int f = 1; f < 5; f++) { const char *s = gt4_mp3_text(i, f); unsigned k = 0; while (s[k]) k++; text += k + 1; }
 const unsigned size = (library->count + n) * sizeof(Song) + text;
 char *block = (char *)func_004AC430(size, 1);
 if (!block) return;
 Song *songs = (Song *)block;
 char *at = block + (library->count + n) * sizeof(Song);
 for (unsigned i = 0; i < library->count; i++) songs[i] = library->songs[i];
 for (int i = 0; i < n; i++) {
  Song &s = songs[library->count + i];
  s.w = library->count ? library->songs[0].w : 0;
  for (int f = 1; f < 5; f++) {
   const char *src = gt4_mp3_text(i, f); unsigned k = 0;
   s.s[f] = at;
   do at[k] = src[k]; while (src[k++]);
   at += k;
  }
  s.s[0] = s.s[1];
 }
 library->songs = songs;
 library->count += n;
 gt4_mp3_block = block;
}
extern "C" void func_0045FDF8(int gt4_a0, int gt4_a1, int gt4_a2, int gt4_a3) {
 char path[0x70];
 struct Loader { char pad[0x10]; Node *node; char pad14[0xc]; } loader;
 if(D_00623998==0) {
  unsigned i=0;
  func_0057DA20(path,D_006AB3D8,D_006AB3E0,func_004624F0(gt4_a0, gt4_a1, gt4_a2, gt4_a3),D_006AB3E8);
  func_004AE230(&loader,path,1);
  Node *node=loader.node;
  func_00460488(node,0,0);
  D_00623998=node;
  gt4_add_mp3(node);
  for(;i<27;i++) {
   unsigned long long key=func_00485BA0(D_006238C0[i].name);
   func_004859F0(D_00846640,key,(long long)i);
  }
  void **buffer=&D_0062399C;
  *buffer=func_004AC430(0x2000,1);
  D_006239A0=0;
 }
}


/* GT4 port: a Jukebox playlist (the Race list, the Slideshow list: GranTurismo4::BGMPlayList) has one entry per
   Library song, in the table's order: { the song's key (the hash of its file name), used, "in the list", its
   playback place and its Jukebox place, -1 when not in it }. A list saved before your songs joined, when other
   songs were in the folder, or with song keys from another disc is put back in the table's order: each song
   keeps its entry by its key, a new song comes in not in the list, and a song whose file is gone leaves it with
   the playback and Jukebox places closed up separately. The disc's own new songs (the other soundtrack was chosen:
   hal::EuropeImage) join at the end of a list that had all of its kind, as in a new game; a list with some taken
   out is the player's own, and keeps to the songs both discs have. If active songs were lost and none remain, the disc's
   own tracks for that list are restored instead of leaving races silent (while a list whose keys all matched
   and had no active songs stays intentionally empty). The Jukebox reads the lists (MPlayList__get_play_data.cpp),
   a race copies one (RacePS2Base__virtual_102.cpp, RacePhotoMode__virtual_102.cpp): both put them right first. */
extern char *D_00622F4C;
extern "C" long long func_0044FEC0(const char *);
extern "C" void func_00437E98(void *, signed char);
extern "C" void gt4_dbg(const char *, ...);

struct BGMPlayEnt { long long id; unsigned char t8, t9; signed char a, b; char pad[4]; };

static int starts_with(const char *s, const char *p) {
 if (!s) return 0;
 while (*p) if (*s++ != *p++) return 0;
 return 1;
}

static void compact_order(BGMPlayEnt *e, int count, int which) {
 unsigned char done[128];
 for (int i = 0; i < count; i++) done[i] = 0;
 for (int place = 0;; place++) {
  int next = -1, best = 128;
  for (int i = 0; i < count; i++) {
   if (!e[i].t9 || done[i]) continue;
   int v = which ? (int)e[i].b : (int)e[i].a;
   if (v < 0) v = 127;
   if (next < 0 || v < best) { next = i; best = v; }
  }
  if (next < 0) break;
  done[next] = 1;
  if (which) e[next].b = (signed char)place;
  else e[next].a = (signed char)place;
 }
}

extern "C" void gt4_mp3_list(void *list) {
 struct L { int n; unsigned short cur; signed char p6; unsigned char flag; short s8; char pad[6]; BGMPlayEnt e[128]; };
 struct Song { const char *s[5]; int w; };
 struct List { Song *songs; unsigned count; };
 L *l = (L *)list;
 int *w = (int *)D_00623998;
 if (!l || !w || w[3] < 3 || l->n < 0 || l->n > 128) return;
 const List *library = (List *)(w + 5) + 2;
 const int count = library->count < 128 ? (int)library->count : 128;
 long long key[128];
 int same = l->n == count;
 for (int i = 0; i < count; i++) {
  key[i] = func_0044FEC0(library->songs[i].s[1]);
  if (same && l->e[i].id != key[i]) same = 0;
 }
 if (same) return;
 BGMPlayEnt old[128];
 const int oldN = l->n;
 for (int i = 0; i < 128; i++) old[i] = l->e[i];
 int dropped = 0;
 for (int j = 0; j < oldN; j++) {
  int found = 0;
  for (int i = 0; i < count && !found; i++) found = old[j].id == key[i];
  if (!found && old[j].t9 != 0) dropped = 1;
 }
 const int slide = D_00622F4C && (char *)l == D_00622F4C + 0x39550;
 const char *prefix = slide ? "photo_" : "race_";
 int whole = 0;
 for (int i = 0; i < count && whole >= 0; i++) {
  if (!starts_with(library->songs[i].s[1], prefix)) continue;
  for (int j = 0; j < oldN; j++) if (old[j].id == key[i]) { whole = old[j].t9 ? whole + 1 : -1; break; }
 }
 int keptActive = 0, joined = 0;
 for (int i = 0; i < count; i++) {
  int j = 0;
  while (j < oldN && old[j].id != key[i]) j++;
  if (j < oldN) {
   l->e[i] = old[j];
   if (l->e[i].t9 != 0) keptActive++;
   else { l->e[i].t8 = 1; l->e[i].a = -1; l->e[i].b = -1; }
  } else {
   l->e[i].id = key[i]; l->e[i].t8 = 1; l->e[i].t9 = 0; l->e[i].a = -1; l->e[i].b = -1;
   for (int k = 0; k < 4; k++) l->e[i].pad[k] = 0;
   if (whole > 0 && starts_with(library->songs[i].s[1], prefix)) { l->e[i].t8 = 0; l->e[i].t9 = 1; joined++; keptActive++; }
  }
 }
 for (int i = count; i < 128; i++) {
  l->e[i].id = 0; l->e[i].t8 = 0; l->e[i].t9 = 1; l->e[i].a = -1; l->e[i].b = -1;
  for (int k = 0; k < 4; k++) l->e[i].pad[k] = 0;
 }
 if (keptActive == 0 && count > 0 && (dropped || oldN == 0)) {
  int matched = 0;
  for (int i = 0; i < count; i++) if (starts_with(library->songs[i].s[1], prefix)) matched++;
  int place = 0;
  for (int i = 0; i < count; i++) {
   if (matched == 0 || starts_with(library->songs[i].s[1], prefix)) {
    l->e[i].t8 = 0; l->e[i].t9 = 1; l->e[i].a = (signed char)place; l->e[i].b = (signed char)place;
    place++;
   } else {
    l->e[i].t8 = 1; l->e[i].t9 = 0; l->e[i].a = -1; l->e[i].b = -1;
   }
  }
  l->n = count;
  l->cur = 0;
  l->flag = 0;
  func_00437E98(l, l->p6 == 1 ? 1 : 0);
  gt4_dbg("jukebox: list %p from %d songs to %d, restored %d disc songs", l, oldN, count, place);
  return;
 }
 if (keptActive > 0) {
  if (dropped || joined) {
   compact_order(l->e, count, 0);
   compact_order(l->e, count, 1);
  }
  if (l->cur >= keptActive) l->cur = 0;
  l->flag = 0;
 } else {
  l->cur = 0;
  l->flag = 1;
 }
 gt4_dbg("jukebox: list %p from %d songs to %d%s", l, oldN, count, dropped || joined ? ", places closed up" : "");
 l->n = count;
}
