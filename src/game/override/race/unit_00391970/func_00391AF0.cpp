/* A sound source's gain and its two sides at the listener (func_00392640: seven a car, each step), with func_0039A7B0 in it.
   GT4 port: in host floats (EE_FLOAT_HOST, tools/port_build.py): nothing here goes back into the race, and 128 cars spent the
   EE's exact divide, square root, sine and cosine on 896 of them */
/* compiler: ee-gcc2.96-no-strict-aliasing */
struct A{float x,y,z;};
struct B{unsigned char flipx,flipy;short pad;float x,y,z;};
struct E{char pad[32];int byDistance;float fall,from;}; /* 44 bytes; at +0x20: 1 / (1 + fall * (d - from)), else 32 / d */
extern "C" E D_00621350[];
/* 0 to a quarter turn */
static inline float sine(float a){float q=a*a;return a*(1.0f+q*(-1.0f/6+q*(1.0f/120+q*(-1.0f/5040+q*(1.0f/362880)))));}
static inline float cosine(float a){float q=a*a;return 1.0f+q*(-0.5f+q*(1.0f/24+q*(-1.0f/720+q*(1.0f/40320-q*(1.0f/3628800)))));}
extern "C" float func_00391AF0(A*p,B*q,float*px,float*py,int i){
 const E&e=D_00621350[i];
 float d=__builtin_sqrtf(p->x*p->x+p->z*p->z);
 if(d<0.25f){float z=p->z-0.25f+d;d=__builtin_sqrtf(p->x*p->x+z*z);}
 if(!(d>1e-6f))d=1e-6f; /* (the EE divides by nothing without a word) */
 float result;
 if(e.byDistance){float past=d-e.from;if(!(past>0.0f))past=0.0f;result=1.0f/(past*e.fall+1.0f);}
 else result=32.0f/d;
 float z=p->z/d,x=p->x/d;
 float angle=(x+1.0f)*0x1.921fb4p-1f;
 if(angle<0.0f)angle=0.0f;
 if(angle>=0x1.921fb4p+0f)angle=0x1.921fb4p+0f;
 *px=cosine(angle);
 *py=sine(angle);
 int a=q->flipx!=0;int b=q->flipy!=0;
 q->y=p->y;q->z=z;q->x=x;
 if(z<0){if(x>=0)a=b;else b=a;}else{if(x>=0)a=b^1;else b=a^1;}
 q->flipy=b;q->flipx=a;
 if((unsigned char)a)*px=-*px;
 if(q->flipy)*py=-*py;
 return result;
}
