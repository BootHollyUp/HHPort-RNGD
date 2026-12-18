// Standalone Android diagnostic. Use a writable temporary directory.
// All bytes are synthetic. No external files are read.
#include "ffactory.h"
#include "wwfile.h"
#include "mixfile.h"
#include "realcrc.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>

static void put32(unsigned char *p, uint32_t v) {
  for (int i=0;i<4;i++) p[i]=static_cast<unsigned char>(v>>(8*i));
}
static bool check(const unsigned char *data, size_t length, bool valid, bool payload) {
  char name[] = "ccr-test-XXXXXX";
  int fd = mkstemp(name);
  if (fd < 0) { perror("mkstemp"); return false; }
  bool ok = write(fd,data,length)==static_cast<ssize_t>(length);
  if(close(fd)!=0) ok=false;
  if(ok) {
    RawFileFactoryClass fs;
    MixFileFactoryClass archive(name,&fs);
    ok=archive.Is_Valid()==valid;
    if(ok && valid) {
      auto *file=archive.Get_File("probe.bin");
      ok=(file!=nullptr)==payload;
      if(file) {
        char buf[5]={};
        ok=ok && file->Open(FileClass::READ) && file->Size()==4 &&
           file->Read(buf,4)==4 && memcmp(buf,"TEST",4)==0;
        archive.Return_File(file);
      }
    }
  }
  return unlink(name)==0 && ok;
}
int main() {
  unsigned char data[51]={};
  memcpy(data,"MIX1",4);
  put32(data+4,20); put32(data+8,36);
  memcpy(data+16,"TEST",4); put32(data+20,1);
  put32(data+24,CRC_Stringi("PROBE.BIN")); put32(data+28,16); put32(data+32,4);
  put32(data+36,1); data[40]=10; memcpy(data+41,"probe.bin",10);
  if(!check(data,sizeof(data),true,true)) return 1;
  if(!check(data,11,false,false)) return 2;
  put32(data+32,0xffffffffu);
  if(!check(data,sizeof(data),false,false)) return 3;
  put32(data+20,0x7fffffffu);
  if(!check(data,sizeof(data),false,false)) return 4;
  put32(data+20,0); put32(data+36,0);
  if(!check(data,sizeof(data),true,false)) return 5;
  puts("PASS: synthetic MIX1 read and bounds checks");
  return 0;
}
