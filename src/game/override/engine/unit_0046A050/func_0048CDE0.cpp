/* compiler: ee-gcc2.96-no-strict-aliasing */
struct Vec4 { float x,y,z,w; };
extern "C" void func_0048CA50(Vec4 *,const Vec4 *,const Vec4 *,float) throw(); // MIPS: a0=out, a1/a2 = caller's own a1/a2 (untouched), f12 = caller's f12 (untouched)
extern "C" void func_0048A0C0(Vec4 *, const Vec4 *) throw();
extern "C" void func_0048CDE0(Vec4 *a,const Vec4 *b,const Vec4 *c,float d) { // MIPS: a1,a2,f12 pass through to func_0048CA50 (was declared float b,c,d)
    Vec4 t; Vec4 *tp=&t; Vec4 q; Vec4 v;
    func_0048CA50(&t,b,c,d);
    Vec4 *vp=&v;
    vp->x=tp->x; v.y=tp->y; v.z=tp->z; v.w=tp->w;
    func_0048A0C0(vp,a);
    float *px=&q.x;
    int ky=4,kz=8,kw=12;
    float *py=(float*)((char*)&q+ky), *pz=(float*)((char*)&q+kz), *pw=(float*)((char*)&q+kw);
    *px=vp->x; *py=v.y; *pz=v.z; *pw=v.w;
    a->x=*px; a->y=q.y; a->z=q.z; a->w=q.w;
}
