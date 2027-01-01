#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
static sigjmp_buf target;
static char alt[131072];
static int flags(void){ stack_t s; sigaltstack(0,&s); return s.ss_flags; }
static void on(int s){ siglongjmp(target,1); }
static int recurse(int d){ volatile char p[1024]; p[d%1024]=(char)d; return recurse(d+1)+p[d%512]; }
int main(int argc,char**argv){
  setvbuf(stdout,0,_IONBF,0);
  stack_t s={alt,sizeof alt,0}; sigaltstack(&s,0);
  int fills[3]={0x00,0xff,0xfe};
  for(int i=0;i<3;i++){
    memset(target,fills[i],sizeof target);
    int before=flags();
    if(!sigsetjmp(target,1)){ int saved; memcpy(&saved,(char*)target+0xbc,4); printf("sigsetjmp fill=%02x before=%x saved=%x ",fills[i],before,saved); siglongjmp(target,1); }
    printf("after=%x\n",flags());
    memset(target,0,sizeof target); ((int*)target)[0xbc/4]=0;
    if(!sigsetjmp(target,1)){ ((int*)target)[0xbc/4]=0; siglongjmp(target,1); }
    memset(target,fills[i],sizeof target);
    before=flags();
    if(!_setjmp(target)){ printf("_setjmp   fill=%02x before=%x ",fills[i],before); _longjmp(target,1); }
    printf("after=%x\n",flags());
  }
  struct sigaction a; memset(&a,0,sizeof a); a.sa_handler=on; a.sa_flags=SA_ONSTACK;
  sigaction(SIGSEGV,&a,0); sigaction(SIGBUS,&a,0);
  int fill=argc>1?0xff:0;
  for(int i=0;i<20;i++){ memset(target,fill,sizeof target); if(!sigsetjmp(target,1)) recurse(0); }
  printf("20 overflows contained, fill=%02x\n",fill);
  return 0; }
