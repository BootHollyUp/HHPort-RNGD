// Standalone Android check (arm64 executable, e.g. adb push to /data/local/tmp).
// All data is synthetic: no game files are read.
//  1. Pointers in chunk files are 32-bit on disk on LP64 (REBEL_CHUNK_POINTER_IDS):
//     per-file IDs on save, zero-extension on load, Win32-written files.
//  2. Rebel_Resolve_Path keeps REBEL_CASE_ROOT verbatim even when its parents
//     cannot be listed (/data on Android), and matches letter case below it.
#include "chunkio.h"
#include "ramfile.h"
#include "rebel_path.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

static int Failures = 0;
#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                                           \
      Failures++;                                                                                                      \
    }                                                                                                                  \
  } while (0)

static uint32_t get32(const unsigned char *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void Check_Pointer_IDs() {
#ifndef REBEL_CHUNK_POINTER_IDS
  puts("SKIP pointer IDs: 32-bit build");
#else
  int a = 1, b = 2, c = 3;
  int *pa = &a;
  int *pnull = nullptr;
  int *arr[3] = {&b, nullptr, &c};
  const void *clash1 = (const void *)(uintptr_t)0x100001234ull;
  const void *clash2 = (const void *)(uintptr_t)0x200001234ull;
  const void *low_zero = (const void *)(uintptr_t)0x300000000ull;

  static unsigned char buf[512];
  memset(buf, 0, sizeof(buf));
  uint32_t id_a = 0, id_b = 0, id_c = 0;
  int length = 0;
  {
    RAMFileClass file(buf, sizeof(buf));
    file.Open(FileClass::WRITE);
    ChunkSaveClass csave(&file);
    csave.Begin_Chunk(0x100);
    WRITE_MICRO_CHUNK(csave, 1, pa);
    WRITE_MICRO_CHUNK(csave, 2, pnull);
    csave.Begin_Micro_Chunk(3);
    CHECK(csave.Write(arr, sizeof(arr)) == sizeof(arr));
    csave.End_Micro_Chunk();
    csave.End_Chunk();

    id_a = csave.Pointer_ID(pa);
    id_b = csave.Pointer_ID(&b);
    id_c = csave.Pointer_ID(&c);
    CHECK(id_a == (uint32_t)(uintptr_t)pa); // low 32 bits kept when free
    CHECK(csave.Pointer_ID(nullptr) == 0);
    uint32_t k1 = csave.Pointer_ID(clash1), k2 = csave.Pointer_ID(clash2);
    CHECK(k1 == 0x1234u);
    CHECK(k2 != k1 && k2 != 0);
    CHECK(csave.Pointer_ID(clash2) == k2); // stable
    CHECK(csave.Pointer_ID(low_zero) != 0);
    length = file.Size();
    file.Close();
  }
  // Chunk header (8) + micro headers (2 each) + 4 + 4 + 12 bytes of IDs.
  CHECK(length == 8 + 2 + 4 + 2 + 4 + 2 + 12);
  CHECK(get32(buf + 4) == (uint32_t)(length - 8));
  CHECK(buf[8] == 1 && buf[9] == 4 && get32(buf + 10) == id_a);
  CHECK(buf[14] == 2 && buf[15] == 4 && get32(buf + 16) == 0);
  CHECK(buf[20] == 3 && buf[21] == 12);
  CHECK(get32(buf + 22) == id_b && get32(buf + 26) == 0 && get32(buf + 30) == id_c);

  {
    RAMFileClass file(buf, length);
    file.Open(FileClass::READ);
    ChunkLoadClass cload(&file);
    CHECK(cload.Open_Chunk() && cload.Cur_Chunk_ID() == 0x100);
    void *old_a = (void *)1, *old_null = (void *)1;
    int *old_arr[3] = {};
    while (cload.Open_Micro_Chunk()) {
      switch (cload.Cur_Micro_Chunk_ID()) {
        READ_MICRO_CHUNK(cload, 1, old_a);
        READ_MICRO_CHUNK(cload, 2, old_null);
      case 3:
        CHECK(cload.Read(old_arr, sizeof(old_arr)) == sizeof(old_arr));
        break;
      }
      cload.Close_Micro_Chunk();
    }
    cload.Close_Chunk();
    CHECK(old_a == (void *)(uintptr_t)id_a);
    CHECK(old_null == nullptr);
    CHECK(old_arr[0] == (int *)(uintptr_t)id_b && old_arr[1] == nullptr && old_arr[2] == (int *)(uintptr_t)id_c);
  }

  // A chunk as the 32-bit Windows tools wrote it: a 4-byte pointer above
  // 2 GiB must come back zero-extended, as every other reader of it does.
  unsigned char win32[] = {0x00, 0x02, 0, 0, 6, 0, 0, 0, 7, 4, 0x34, 0x12, 0x00, 0x80};
  {
    RAMFileClass file(win32, sizeof(win32));
    file.Open(FileClass::READ);
    ChunkLoadClass cload(&file);
    CHECK(cload.Open_Chunk() && cload.Cur_Chunk_ID() == 0x200);
    void *old_ptr = nullptr;
    CHECK(cload.Open_Micro_Chunk() && cload.Cur_Micro_Chunk_ID() == 7);
    CHECK(cload.Read(&old_ptr, sizeof(old_ptr)) == sizeof(old_ptr));
    CHECK(old_ptr == (void *)(uintptr_t)0x80001234u);
    cload.Close_Micro_Chunk();
    cload.Close_Chunk();
  }
  puts(Failures ? "pointer IDs: failures above" : "PASS: 32-bit chunk pointer IDs (save, load, arrays, clashes, Win32 file)");
#endif
}

static void Check_Case_Root() {
  char tmpl[] = "/data/local/tmp/ccr-case-XXXXXX";
  if (!mkdtemp(tmpl)) {
    perror("mkdtemp");
    Failures++;
    return;
  }
  const std::string root = tmpl;
  const std::string data = root + "/Data";
  CHECK(mkdir(data.c_str(), 0700) == 0);
  setenv("REBEL_CASE_ROOT", (root + "/").c_str(), 1); // trailing slash tolerated

  CHECK(Rebel_Resolve_Path((root + "/DATA\\SAVE\\").c_str()) == data + "/SAVE");
  CHECK(Rebel_Resolve_Path((root + "/data/x.ini").c_str()) == data + "/x.ini");
  CHECK(Rebel_Resolve_Path(root.c_str()) == root);
  // Outside the root nothing changes.
  CHECK(Rebel_Resolve_Path("/data/local/tmp") == "/data/local/tmp");

  rmdir(data.c_str());
  rmdir(root.c_str());
  puts(Failures ? "case root: failures above" : "PASS: case root kept verbatim, letter case matched below it");
}

int main() {
  Check_Pointer_IDs();
  Check_Case_Root();
  if (Failures) {
    printf("%d check(s) failed\n", Failures);
    return 1;
  }
  return 0;
}
