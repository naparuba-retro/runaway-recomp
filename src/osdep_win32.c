#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
/* WINDOWS ONLY: the original image range must belong to our exe (linked /BASE:0x400000 /FIXED).
   On Linux: link -m32 and mmap(0x400000.., MAP_FIXED_NOREPLACE) instead. */
#ifdef NATIVE_RECOMP
/* native recompilation: our code is big, so it lives elsewhere (/BASE:0x10000000) and the original image range is reserved at run time */
#define orig_area ((char*)VirtualAlloc((void*)0x400000, 0x6c0000, MEM_RESERVE|MEM_COMMIT, PAGE_READWRITE))
#else
#ifdef NATIVE_BOOT
/* the native exe: the range is a (zero-filled) block at the head of .text, so that the exe's own code comes after the original's whole address range;
   the game's code itself is in native_game.dll.  Made writable+executable at start (original code addresses get trampolines). */
#pragma section(".text$a", read, execute)
__declspec(allocate(".text$a")) char orig_area[0x6c0000 - 0x1000];
#else
#pragma bss_seg(".orig")
char orig_area[0x6c0000];
#pragma bss_seg()
#endif
#endif
static unsigned char* rd(const char* p,long* n){FILE*f=fopen(p,"rb");if(!f)return 0;fseek(f,0,SEEK_END);*n=ftell(f);fseek(f,0,SEEK_SET);unsigned char*b=malloc(*n);fread(b,1,*n,f);fclose(f);return b;}
int setup_memory(const char* exe){
  long n; unsigned char* b; 
#ifdef NATIVE_BOOT
  {DWORD old; VirtualProtect((void*)0x401000,0x6c0000-0x1000,PAGE_EXECUTE_READWRITE,&old);}
#endif
  if(!orig_area){printf("cannot reserve 0x400000: error %lu\n",GetLastError());{MEMORY_BASIC_INFORMATION m;unsigned a;for(a=0x400000;a<0xb00000;a=(unsigned)((char*)m.BaseAddress+m.RegionSize)){VirtualQuery((void*)a,&m,sizeof m);if(m.State!=MEM_FREE)printf("%p +%x state %lx type %lx\n",m.BaseAddress,(unsigned)m.RegionSize,m.State,m.Type);}}return 1;} setvbuf(stdout,NULL,_IONBF,0); b=rd(exe,&n); if(!b) return 1;
  IMAGE_DOS_HEADER* d=(IMAGE_DOS_HEADER*)b; IMAGE_NT_HEADERS32* nt=(IMAGE_NT_HEADERS32*)(b+d->e_lfanew);
  void* base=(void*)nt->OptionalHeader.ImageBase;
  IMAGE_SECTION_HEADER* s=IMAGE_FIRST_SECTION(nt); int i,copied=0;
  for(i=0;i<nt->FileHeader.NumberOfSections;i++){
    if(!memcmp(s[i].Name,".text",5)) continue;
    memcpy((char*)base+s[i].VirtualAddress,b+s[i].PointerToRawData,s[i].SizeOfRawData); copied++;
  }
  printf("mapped image at %p, copied %d data sections\n",base,copied); return 0;
}
int load_block(const char* path,int idx,unsigned dst){
  long n; unsigned char* b=rd(path,&n); if(!b) return -1;
  unsigned T=*(unsigned*)b; unsigned* t=(unsigned*)b; unsigned cnt=T/8;
  unsigned off=t[idx],sz=t[cnt+idx]; memcpy((void*)dst,b+off,sz); free(b); return (int)sz;
}
void* alloc_buf(unsigned n){return calloc(1,n);}
int dump_mem(const char* p,unsigned addr,unsigned n){FILE*f=fopen(p,"wb");if(!f)return 1;fwrite((void*)addr,1,n,f);fclose(f);return 0;}
int load_raw(const char* path,long off,unsigned n,unsigned dst){
  FILE*f; printf("load_raw %s off=%ld n=%x dst=%x\n",path,off,n,dst); f=fopen(path,"rb"); if(!f) return -1; fseek(f,off,SEEK_SET); n=(unsigned)fread((void*)dst,1,n,f); fclose(f); return (int)n;
}

/* print where an unhandled crash happened (look the address up in build/runaway.map) */
static LONG WINAPI crash_filter(EXCEPTION_POINTERS* ep) {
    printf("CRASH code %08lx at eip %08lx, address %08lx""\n", (unsigned long)ep->ExceptionRecord->ExceptionCode, (unsigned long)(size_t)ep->ExceptionRecord->ExceptionAddress, ep->ExceptionRecord->NumberParameters > 1 ? (unsigned long)ep->ExceptionRecord->ExceptionInformation[1] : 0ul);
    fflush(stdout);
    return EXCEPTION_EXECUTE_HANDLER;
}
void install_crash_handler(void) { SetUnhandledExceptionFilter(crash_filter); }
