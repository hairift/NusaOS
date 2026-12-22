"""Uji fungsi penulisan PTY pada host dengan pembaca dan kunci simulasi."""
from pathlib import Path
import subprocess
import tempfile
s = Path('src/kernel/filesystems/dev/dev_pty.c').read_text()
# Kompilasi fungsi kernel asli agar perubahan perilaku terdeteksi.
kode = r'''
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#include <errno.h>
#include <termios.h>
#include <fcntl.h>
#include <sys/epoll.h>
#define ERR(n) (-(size_t)n)
#define PTY_BUFF_SIZE 4096
typedef struct { int LOCK_PTY, masterFds; size_t ptrMaster; struct termios term; uint8_t bufferMaster[PTY_BUFF_SIZE]; } PtyPair;
typedef struct { PtyPair* dir; int flags; } OpenFile;
static PtyPair p;
static uint8_t hasil[65536];
static size_t total;
void spinlockAcquire(int* k){assert(!*k); *k=1;}
void spinlockRelease(int* k){assert(*k); *k=0;}
void pollInstanceRing(size_t id,int e){assert(id==(size_t)&p && e==EPOLLIN && !p.LOCK_PTY);}
void handControl(void){
  assert(!p.LOCK_PTY && p.ptrMaster<=PTY_BUFF_SIZE);
  memcpy(hasil+total,p.bufferMaster,p.ptrMaster); total+=p.ptrMaster; p.ptrMaster=0;
}
''' + s[s.index('size_t ptsWriteInner(PtyPair *pair, uint8_t *in, size_t limit) {'):s.index('size_t ptsIoctl(OpenFile *fd, uint64_t request, void *arg) {')] + r'''
int main(void){
  p.masterFds=1; p.term.c_oflag=OPOST|ONLCR;
  OpenFile fd={&p,0};
  uint8_t teks[20000], harap[40000]; size_t n=0;
  for(size_t i=0;i<sizeof teks;i++){
    teks[i]=(i%4096==4095||i%7==6)?'\n':'A';
    if(teks[i]=='\n')harap[n++]='\r';
    harap[n++]=teks[i];
  }
  assert(ptsWrite(&fd,teks,sizeof teks)==sizeof teks); handControl();
  assert(total==n && !memcmp(hasil,harap,n));
  fd.flags=O_NONBLOCK;
  p.ptrMaster=4095;
  assert(ptsWrite(&fd,(uint8_t*)"\n",1)==ERR(EWOULDBLOCK));
  assert(ptsWrite(&fd,(uint8_t*)"xx",2)==1);
  assert(p.ptrMaster==4096);
  p.masterFds=0; assert(ptsWrite(&fd,teks,1)==ERR(EIO)); assert(!ptsWrite(&fd,teks,0));
}
'''
with tempfile.TemporaryDirectory() as folder:
    jalur = Path(folder) / "uji"
    subprocess.run(
        ["gcc", "-fsanitize=address,undefined", "-x", "c", "-o", jalur, "-"],
        input=kode.encode(), check=True,
    )
    subprocess.run([jalur], check=True, timeout=10)
print("Uji PTY lulus")
