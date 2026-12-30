/* the native recompilation: like build/stdafx.h, but `code` (a function through a pointer) takes any arguments, as in the original compiler */
typedef unsigned int undefined3;
typedef unsigned int pointer32;
typedef long double float10;
double __cdecl cos(double); double __cdecl sin(double);
#define fcos(x) ((float10)cos((double)(x)))      /* x87 instructions the decompiler shows as functions */
#define fsin(x) ((float10)sin((double)(x)))
typedef int (__stdcall code)();
typedef unsigned long long ulonglong;
typedef long long longlong;
typedef int int3;
typedef unsigned int uint3;
typedef unsigned char bool;
typedef short sbyte2;
#define true 1
#define false 0
#define CONCAT11(a,b) ((unsigned short)(((unsigned short)(unsigned char)(a)<<8)|(unsigned char)(b)))
#define CONCAT22(a,b) ((unsigned int)(((unsigned int)(unsigned short)(a)<<16)|(unsigned short)(b)))
#define CONCAT31(a,b) ((unsigned int)(((unsigned int)(a)<<8)|(unsigned char)(b)))
#define CONCAT13(a,b) ((unsigned int)(((unsigned int)(unsigned char)(a)<<24)|((unsigned int)(b)&0xffffff)))
#define CONCAT12(a,b) ((unsigned int)(((unsigned int)(unsigned char)(a)<<16)|(unsigned short)(b)))
#define CONCAT14(a,b) ((ulonglong)(((ulonglong)(unsigned char)(a)<<32)|(unsigned int)(b)))
#define CONCAT24(a,b) ((ulonglong)(((ulonglong)(unsigned short)(a)<<32)|(unsigned int)(b)))
#define CONCAT26(a,b) ((ulonglong)(((ulonglong)(unsigned short)(a)<<48)|((ulonglong)(b)&0xffffffffffffULL)))
#define CONCAT44(a,b) ((ulonglong)(((ulonglong)(unsigned int)(a)<<32)|(unsigned int)(b)))
#define SUB21(x,n) ((unsigned char)((unsigned short)(x)>>(8*(n))))
#define SUB42(x,n) ((unsigned short)((unsigned int)(x)>>(8*(n))))
#define SUB84(x,n) ((unsigned int)((ulonglong)(x)>>(8*(n))))
#define SBORROW2(a,b) ((((short)(a)<0)!=((short)(b)<0))&&((((short)((short)(a)-(short)(b)))<0)!=((short)(a)<0)))
#define SBORROW4(a,b) ((((int)(a)<0)!=((int)(b)<0))&&((((int)((int)(a)-(int)(b)))<0)!=((int)(a)<0)))
#define CARRY4(a,b) (((unsigned int)((unsigned int)(a)+(unsigned int)(b)))<(unsigned int)(a))
#define ROUND(x) ((int)((x)+0.5))
#define NAN(x) ((x)!=(x))
#define SUB41(x,n) ((unsigned char)((unsigned int)(x)>>(8*(n))))

#include "types.h"
#include "globals.h"
#include "extra.h"

static unsigned native_s5;
double native_floor(); double native_ceil(); int native_ftol(void);
#include "native_names.h"
static unsigned native_caps[4];
void native_dbg(const char*, unsigned);
static int native_f(float x) { return *(int*)&x; }
#include "native_sfix.h"
void native_dbgs(const char*, const char*);
const char* native_binkerr(void);
int native_diff_enter(unsigned, int, int, int); void native_diff_snap(int); void native_diff_restore(int); void native_diff_leave(void); int native_diff_orig(unsigned, int*, int, int); void native_diff_report(unsigned, int, int, int);
int native_orig_call(unsigned, int*, int, int);
void* __stdcall CreateThread(void*, unsigned, void*, void*, unsigned, unsigned*);
void native_hit(const char*);
extern int native_no_pause;
int native_win_ready(void);
long long native_ftolv(long double x);
double native_sqrt(double x);
#define ROUND(x) (x)      /* "(longlong)ROUND(x)" = __ftol(): it truncates */
#define SQRT(x) native_sqrt((double)(x))
double native_rnd(double x);
void native_alpha_table(void);
double native_sq(double x);
extern int native_vtmp[4];

int native_vol8fe93d(void);
unsigned short native_rnd16(unsigned x);
