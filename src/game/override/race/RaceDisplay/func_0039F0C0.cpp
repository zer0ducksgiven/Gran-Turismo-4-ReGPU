/* GT4 port: a car's place in the race is a byte: unsigned, or the 128th of a field of 128 reads as -128 */
struct Value{char pad[1459];unsigned char id;};struct Entry{char pad[24];Value*value;};struct List{int count;int unused;Entry**items;};struct Owner{char pad[96];List*list;};struct S{int unused;Owner*owner;};
extern "C" int func_0039F0C0(S*s,int id){List*l=s->owner->list;int count=l->count;for(int i=0;i<count;i++){if(l->items[i]->value->id==id)return i;}return -1;}
