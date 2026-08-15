#include "platform_detect_macro.h"
#if defined(TARGET_ARCH_ARM64)

#include "dobby/dobby_internal.h"

#include "core/assembler/assembler-arm64.h"
#include "core/codegen/codegen-arm64.h"

#include "MemoryAllocator/NearMemoryAllocator.h"
#include "InstructionRelocation/arm64/InstructionRelocationARM64.h"
#include "InterceptRouting/RoutingPlugin.h"

using namespace zz::arm64;

Trampoline *GenerateNormalTrampolineBuffer(addr_t from, addr_t to) {
  __FUNC_CALL_TRACE__();
  TurboAssembler turbo_assembler_(from);
#undef _
#define _ turbo_assembler_. // NOLINT: clang-tidy

  int tramp_type = 0;
  uint64_t distance = llabs((int64_t)(from - to));
  uint64_t adrp_range = ((uint64_t)1 << (2 + 19 + 12 - 1));
  if (distance < adrp_range) {
    tramp_type = TRAMPOLINE_ARM64_ADRP_ADD_BR;
    _ AdrpAdd(TMP_REG_0, from, to);
    _ br(TMP_REG_0);
    DEBUG_LOG("[trampoline] use [adrp, add, br]");
  } else {
    /* shadowhook wxshadow 适配（2026-08-16）：far stub 由 [LDR literal; BR; .dword]
     * 改为 [MOVZ; MOVK x3; BR] literal-free 形式。
     * 原因：stub 经 DobbyCodePatch → wxshadow 影子页下发后，执行视图在 shadow、
     * 数据读视图在原页——同页 LDR literal 会读到原页垃圾（ng1ok 同页 livelock 同类）。
     * MOVZ/MOVK 不读任何内存，任意 64 位地址可达；stub 16B→20B，
     * trampoline_size()/relocator 按实际 buffer 自适应。 */
    tramp_type = TRAMPOLINE_ARM64_MOV_MOVK_BR;
    _ Mov(TMP_REG_0, (uint64_t)to);
    _ br(TMP_REG_0);
    DEBUG_LOG("[trampoline] use [movz, movk x3, br] (literal-free)");
  }

  // bind all labels
  _ relocDataLabels();

  auto tramp_buffer = turbo_assembler_.code_buffer();
  auto tramp_block = tramp_buffer->dup();
  auto tramp = new Trampoline(tramp_type, tramp_block);
  DEBUG_LOG("[trampoline] trampoline addr: %p(temp), %p(real), size: %d", tramp->addr(), from, tramp->size());
  debug_hex_log_buffer((uint8_t *)tramp->addr(), tramp->size());
  return tramp;
}

#endif
