/* compiler: ee-gcc2.96-no-strict-aliasing */
/* port (Vspec menus): L1/R1 (keys 0xFFC8/0xFFD2; Page Up/Down) move the focus up to ten places back or on,
   along the axis of the last arrow move that went somewhere (a list down, a carousel across), with one
   sound. Only with Vspec on, in the pad's focus mode, and only when nothing on the page took the key. */
#include "vspec.h"
struct Obj { char pad[0xDC]; char *str; };
struct Event { char pad[0x20]; unsigned key; int pad24; float x,y; };
struct Context { char pad[0x1D50]; int mode; };
struct Rep { int len,cap,ref,sel; };
struct VObj { int pad; char *vt; };
struct VE { short d,i; int (*fn)(void *); };
extern char D_00698A18[];
extern "C" int mWidget__onKeyPress(Obj*,Context*,Event*);
extern "C" int func_00233E08(Obj*) throw();
extern "C" int func_00234810(Obj*,int,float,float) throw();
extern "C" void *func_00235C00(Obj*);
extern "C" void func_00277850(void*,Context*,void*);
extern "C" void func_00282D80(void*,Context*,void*);
extern "C" void func_00277438(void*,int);
extern "C" void func_00282968(void*,int);
extern "C" void func_0023FB80(void*);
extern "C" void func_0023F8C8(int,const char*);
extern "C" void func_0023DDF0(void*,int);
static inline int vcall(VObj *o) { VE *e=(VE*)(o->vt+0x190);return e->fn((char*)o+e->d); }
static inline int move(Obj*self,float x,float y,int*buf) {
    if(func_00234810(self,0,x,y)) {
        func_0023FB80(buf);
        char **p=&self->str;
        char *str=*p;
        int len=((Rep*)(str-16))->len;
        int val=buf[0];
        const char *text;
        if(len==0) text=D_00698A18;
        else {str[len]=0;text=*p;}
        func_0023F8C8(val,text);
        func_0023DDF0(buf,2);
    }
    return 1;
}
static int lastAxis = 1; /* 0 across, 1 up and down */
static inline int steps(Obj*self,int axis,float d) {
    int i,moved=0;
    for(i=0;i<10;i++) {
        if(!func_00234810(self,0,axis?0.0f:d,axis?d:0.0f)) break;
        moved=1;
    }
    return moved;
}
static inline int jump(Obj*self,int on,int*buf) {
    const float d=on?1.0f:-1.0f;
    int moved=steps(self,lastAxis,d);
    if(!moved && steps(self,!lastAxis,d)) moved=1, lastAxis=!lastAxis; /* arrows a page took itself say nothing */
    if(moved) {
        func_0023FB80(buf);
        char **p=&self->str;
        char *str=*p;
        int len=((Rep*)(str-16))->len;
        const char *text;
        if(len==0) text=D_00698A18;
        else {str[len]=0;text=*p;}
        func_0023F8C8(buf[0],text);
        func_0023DDF0(buf,2);
    }
    return 1;
}
extern "C" int mRootWindow__onKeyPress(Obj*self,Context*ctx,Event*event) {
    int buf[4];
    int r=mWidget__onKeyPress(self,ctx,event);
    if(r==0) {
        unsigned k=event->key;
        if(k==0xFF52||k==0xFF97||k==0xFF54||k==0xFF99) lastAxis=1;
        else if(k==0xFF51||k==0xFF96||k==0xFF53||k==0xFF98) lastAxis=0;
        switch(event->key) {
        case 0xFFC8: case 0xFF55:
            if(ctx->mode && gt4_vspec_feature("l1r1_jump")) r=jump(self,0,buf);
            break;
        case 0xFFD2: case 0xFF56:
            if(ctx->mode && gt4_vspec_feature("l1r1_jump")) r=jump(self,1,buf);
            break;
        case 0xFF0D:
            r=0;
            func_00277850(buf,ctx,func_00235C00(self));
            r = vcall((VObj*)buf[0]) ? 2 : 0;
            func_00277438(buf,2);
            break;
        case 0xFF1B: {
            r=0;
            void *p=func_00235C00(self);
            func_00282D80(buf,ctx,p?p:self);
            r = vcall((VObj*)buf[0]) ? 2 : 0;
            func_00282968(buf,2);
            break;
        }
        case 0xFF52: case 0xFF97:
            if(ctx->mode) r=move(self,0.0f,-1.0f,buf);
            break;
        case 0xFF54: case 0xFF99:
            if(ctx->mode) r=move(self,0.0f,1.0f,buf);
            break;
        case 0xFF51: case 0xFF96:
            if(ctx->mode) r=move(self,-1.0f,0.0f,buf);
            break;
        case 0xFF53: case 0xFF98:
            if(ctx->mode) r=move(self,1.0f,0.0f,buf);
            break;
        case 0xFEFA:
            if(func_00233E08(self)) r=move(self,event->x,event->y,buf);
            break;
        case 0xFEE4:
            if(func_00233E08(self)) r=move(self,-0.70710677f,-0.70710677f,buf);
            break;
        case 0xFEE5:
            if(func_00233E08(self)) r=move(self,0.70710677f,-0.70710677f,buf);
            break;
        case 0xFEE6:
            if(func_00233E08(self)) r=move(self,-0.70710677f,0.70710677f,buf);
            break;
        case 0xFEE7:
            if(func_00233E08(self)) r=move(self,0.70710677f,0.70710677f,buf);
            break;
        default: break;
        }
    }
    return r;
}
