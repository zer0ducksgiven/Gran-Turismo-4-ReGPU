/* GT4 port: dot() multiplies in the PS2 operand order (see below): replays need it bit for bit. */
/* compiler: ee-gcc2.96-no-strict-aliasing */
typedef unsigned int u128 __attribute__((mode(TI)));
struct V {
 float x,y,z,w;
 V() {}
 V(float a,float b) { (*this)[0]=a;(*this)[1]=b; }
 void set(float a,float b) { x=a;y=b; }
 V(const V &v) { *(u128 *)this=*(const u128 *)&v; }
 V &operator=(const V &v) { *(u128 *)this=*(const u128 *)&v;return *this; }
 float &operator[](int i) {return *(float *)((char*)this+4*i);}
 float operator[](int i) const {return *(const float *)((const char*)this+4*i);}
 float length2() const {return x*x+y*y;}
 V &operator*=(float k) { x*=k;y*=k;return *this; }
 V normalized() const { float k; float n=length2();float one=1.0f;(k) = (one) / __builtin_sqrtf(n);V t(*this);t*=k;return t; }
 // the y product is v.y * y on the PS2 (mul.s $f12, $f12, $f3: gcc kept the -0.5 just stored in y
 // as a register); the EE multiplier is not commutative, and replays part at George V corner 2
 float dot(const V &v) const {return x*v[0]+v[1]*y;}
} __attribute__((aligned(16)));
struct Angle { float value; Angle(float f):value(f) {} } __attribute__((aligned(16)));
extern "C" float func_0059D2A0(float);
extern "C" void func_004256F0(V *, const Angle &, const V *);
extern "C" int func_0040DA48(V *in,V *out) {
 V v((*in)[0],(*in)[2]);V r;V *dir=&r;int ret=0;
 if(v.length2()>0.0f) {
  v=v.normalized();
  if(v[1] < -0.5f) { *out=*in;ret=1; }
  else if(v[1] < 0.70710677f) {
   if(v[0]>0.0f) { dir->set(0.8660254f,-0.5f);func_004256F0(out,1.5707963f-func_0059D2A0(dir->dot(v)),in); }
   else { dir->set(-0.8660254f,-0.5f);func_004256F0(out,-(1.5707963f-func_0059D2A0(dir->dot(v))),in); }
   ret=1;
  }
 }
 return ret;
}
