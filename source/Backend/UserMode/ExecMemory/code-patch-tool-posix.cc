
#include "dobby/dobby_internal.h"

#include <unistd.h>
#include <sys/mman.h>
#include <string.h>

/* shadowhook wxshadow 集成（2026-08-15）：.text 写入可改道 wxshadow 影子页
 * （执行视图 = patch、读视图 = 原字节），不触碰原页 → 无 COW 脏页、
 * mem_vs_disk/CRC 检测面关闭。provider 返回 0 = 已走影子页（本函数直接成功返回）；
 * 非 0 = 回退下方原 mprotect 直写路径（degrade 到旧行为）。 */
extern "C" int (*g_dobby_code_patch_provider)(void *address, const uint8_t *buffer,
                                              uint32_t buffer_size) = nullptr;

#if !defined(__APPLE__)
PUBLIC int DobbyCodePatch(void *address, uint8_t *buffer, uint32_t buffer_size) {
#if defined(__ANDROID__) || defined(__linux__)
  if (g_dobby_code_patch_provider != nullptr &&
      g_dobby_code_patch_provider(address, buffer, buffer_size) == 0) {
    addr_t clear_start_ = (addr_t)address;
    ClearCache((void *)clear_start_, (void *)(clear_start_ + buffer_size));
    return 0;
  }

  int page_size = (int)sysconf(_SC_PAGESIZE);
  uintptr_t patch_page = ALIGN_FLOOR(address, page_size);
  uintptr_t patch_end_page = ALIGN_FLOOR((uintptr_t)address + buffer_size, page_size);

  // change page permission as rwx
  mprotect((void *)patch_page, page_size, PROT_READ | PROT_WRITE | PROT_EXEC);
  if (patch_page != patch_end_page) {
    mprotect((void *)patch_end_page, page_size, PROT_READ | PROT_WRITE | PROT_EXEC);
  }

  // patch buffer
  memcpy(address, buffer, buffer_size);

  // restore page permission
  mprotect((void *)patch_page, page_size, PROT_READ | PROT_EXEC);
  if (patch_page != patch_end_page) {
    mprotect((void *)patch_end_page, page_size, PROT_READ | PROT_EXEC);
  }

  addr_t clear_start_ = (addr_t)address;
  ClearCache((void *)clear_start_, (void *)(clear_start_ + buffer_size));
#endif
  return 0;
}

#endif