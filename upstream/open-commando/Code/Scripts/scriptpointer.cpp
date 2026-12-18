#include "scriptpointer.h"

#if UINTPTR_MAX > 0xFFFFFFFFu
#include <mutex>
#include <unordered_map>
#include <vector>

namespace {
std::mutex Lock;
std::vector<void *> Pointers;                // token - 1 -> pointer
std::unordered_map<const void *, int> Tokens; // pointer -> token
} // namespace

int Script_Pointer_To_Param(const void *pointer) {
  if (!pointer)
    return 0;
  std::lock_guard<std::mutex> guard(Lock);
  auto it = Tokens.find(pointer);
  if (it != Tokens.end())
    return it->second;
  Pointers.push_back(const_cast<void *>(pointer));
  int token = (int)Pointers.size();
  Tokens.emplace(pointer, token);
  return token;
}

void *Script_Param_To_Pointer(int param) {
  std::lock_guard<std::mutex> guard(Lock);
  return (param > 0 && (size_t)param <= Pointers.size()) ? Pointers[param - 1] : nullptr;
}
#endif
