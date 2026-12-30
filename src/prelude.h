typedef unsigned int undefined3;
typedef unsigned int pointer32;
typedef long double float10;
typedef void code(void);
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
