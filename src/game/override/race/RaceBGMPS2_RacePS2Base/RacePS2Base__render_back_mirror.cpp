/* compiler: ee-gcc2.96-no-strict-aliasing */
typedef int s32;
struct V { short d,i; void *fn; };
struct Buf { int v[15]; };
struct Global { Buf b[2]; int cur; };
extern Global D_0061850C;
#define P(p,o) (*(char **)((char *)(p)+(o)))
#define I(p,o) (*(int *)((char *)(p)+(o)))
#define F(p,o) (*(float *)((char *)(p)+(o)))
typedef char *(*Get)(char *,int);
typedef void (*Act)(char *,float);
typedef void (*Render)(char *,void *,int,int,int,float);
extern "C" {
void func_00105280(void *,int);
int func_001052E0(void *,int,int,int);
void *func_00105378(void *,void *);
void func_001054D8(void *,int,int,int,int);
void func_001056A0(void *);
int func_001058A0(void *);
float func_001058E8(void *);
void func_00342580(void *,float,float);
void func_00396B80(void *,void *,int,float,float);
void func_00396D40(void *);
void CourseData__render_course(void *,void *,void *,int);
void func_00397CE0(void *);
void func_00397D48(void *);
void func_00397DA0(void *,float);
void func_00397DF8(void *);
int ModelSet2__texLOD(int);
int ModelSet2__texLevel(int);
void func_00456918(float);
void func_004A1638(int);
void pglFrontFace(int);
void func_004A3040(float,float,float,float);
void func_004A3078(int);
void func_004A3088(float);
void func_004A3230(int);
void RaceEntryCar__update(int);
void func_004A53F8(...);
void func_004A5400(...);
void pglPushAttrib(int);
void func_004A5688(...);
void func_004A6AF8(int,int,int,int);
void func_004A7454(...);
void func_004A7890(float,float,float);
void func_004AA168(int);
void func_004AB040(int);
void gt4_wide_squeeze(float *); /* port: src/hal/ultrawide.cpp */
int gt4_mirror_whole(void); /* port: runtime/car_detail.c */
void gt4_rygar_mirror_projection(void); /* port: Rygar Edition's night (runtime/rygar_scene.c) */
void gt4_rygar_mirror_begin(void *,const float *);
void gt4_rygar_scene_sky(int); void gt4_rygar_scene_course(int);
void gt4_rygar_mirror_end(void);
}
extern "C" void gt4_cabin_mirror_projection(float *p); /* port: src/hal/mirrors.h */
extern "C" void func_004A74B4(const void *); /* the matrix stack's top: load */
extern "C" void func_004A7550(void *);       /* and store */
extern "C" void RacePS2Base__render_back_mirror(char *self,void *out,int flag) {
 Buf b,aux;
 func_00105378(&b,out);
 func_001054D8(&b,(int)F(self,0xE2E0),(int)F(self,0xE2E4),(int)F(self,0xE2E8),(int)F(self,0xE2EC));
 char *course=P(P(P(self,0x6C),0x80),4);
 char *scene=P(course,0x80);
 V *e=(V *)(P(self,0x64)+0xD0);
 char *cam=((Get)e->fn)(self+e->d,0);
 pglPushAttrib(0x8C7);
 pglFrontFace(1);
 RaceEntryCar__update(1); func_004A53F8(self, out, flag);
 RaceEntryCar__update(0); func_004A53F8(self, out, flag);
 func_001052E0(&aux,2,64,64);
 func_001056A0(&aux);
 func_004A3078(0x80000000);
 func_004A3230(1);
 func_001056A0(&b);
 RaceEntryCar__update(1); func_004A7454(self, out, flag);
 /* port: GT4 has a list of its own of what the mirror shows of a course, for want of the PS2's time: the road, its barriers and a
    building here and there, in a thicker haze and before a blurred picture of a street (report 115: New York without its
    buildings). High and Ultra car detail (runtime/car_detail.c) draw the sky, what is far and the course as the view ahead has them,
    and as far as it does (GT4: 60 m, 120 m) */
 int whole=gt4_mirror_whole()&&P(course,8)&&P(course,0x54);
 float f=60.0f;
 if(flag==0) f=120.0f;
 if(whole&&F(scene,0x20)>f) f=F(scene,0x20);
 F(cam,0xA08)=f;
 V *e10=(V *)(P(cam,0)+0x10);
 ((Act)e10->fn)(cam+e10->d,0.0f);
 float scale=F(self,0xE2F0);
 float ratio=func_001058E8(&b);
 ratio/=func_001058E8(&D_0061850C.b[D_0061850C.cur]);
 /* port: on an ultrawide window the mirror's rectangle is narrower (func_0033EAB8), and the whole
    picture is stretched back on the screen: its view is widened to match, so it shows what it
    does on a 16:9 one, in the same shape */
 gt4_wide_squeeze(&ratio);
 func_004A7890(ratio*scale,scale,1.0f);
 { float p[16]; func_004A7550(p); gt4_cabin_mirror_projection(p); func_004A74B4(p); }
 gt4_rygar_mirror_projection(); /* port */
 func_00456918(1.0f);
 RaceEntryCar__update(0); func_004A7454(self, out, flag);
 func_004A7890(1.0f,1.0f,-1.0f);
 V *e18=(V *)(P(cam,0)+0x18);
 ((Act)e18->fn)(cam+e18->d,0.0f);
 gt4_rygar_mirror_begin(self,(float *)(self+0xE2E0)); /* port */
 func_00397CE0(scene);
 if(!whole) func_00397DA0(scene+0xA90,1.0f);
 func_00397DF8(scene);
 func_004A3040(0.0f,0.0f,0.0f,0.0f);
 func_004A3230(3);
 func_00396B80(course,P(course,whole?0x54:0x60),-1,1.0f,1000.0f);
 if(whole) func_00396D40(course);
 func_004A3230(2);
 gt4_rygar_scene_sky(1); /* port */
 ModelSet2__texLOD(1); ModelSet2__texLevel(1);
 if(whole) CourseData__render_course(course,P(course,8),cam,I(P(course,0x80),0xF30));
 else if(flag && P(course,0x1C)) CourseData__render_course(course,P(course,0x1C),cam,I(P(course,0x80),0xF38));
 else CourseData__render_course(course,P(course,0xC),cam,I(P(course,0x80),0xF38));
 ModelSet2__texLOD(0);
 gt4_rygar_scene_course(1); /* port */
 func_00397D48(scene);
 func_00342580(&b,F(scene,0x3C),1.0f);
 func_004A1638(5);
 V *er=(V *)(P(self,0x64)+0x380);
 /* port: render_cars takes the car left out, then the time. On the PS2 they are in t0 and f12, so their order did not matter; here
    the other way round left out car 0 and drew the rest at a time that is not a number: no cars in the mirror */
 ((Render)er->fn)(self+er->d,&aux,2,0,-1,0.0f);
 gt4_rygar_mirror_end(); /* port */
 func_004AB040(5);func_004AB040(4);func_004AB040(6);
 int width=b.v[6];
 int height=func_001058A0(&b)-1;
 func_004AA168(0);
 width--;
 func_004A6AF8(0,0,0,height);
 func_004A6AF8(0,height,width,height);
 func_004A6AF8(width,height,width,0);
 func_004A6AF8(width,0,0,0);
 func_004A1638(5); func_004A3088(0.0f);
 func_004A3230(2); func_004A3088(1.0f);
 RaceEntryCar__update(1); func_004A5400(self, out, flag);
 RaceEntryCar__update(0); func_004A5400(self, out, flag);
 pglFrontFace(0); func_004A5688(self, out, flag);
 func_00397DA0(scene+0x60,1.0f);
 func_00105280(&aux,2); func_00105280(&b,2);
}
