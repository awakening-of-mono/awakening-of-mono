#include "../../src/kernel/memory/macos_address_backend.h"
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/Passes/PassBuilder.h>
#include <llvm/Plugins/PassPlugin.h>

using namespace llvm;

namespace {
// Do this before optimization. A pointer-to-integer cast can feed a game address comparison
// even when the optimizer would otherwise fold it into a comparison of native pointers.
struct AddressPass : PassInfoMixin<AddressPass> {
    PreservedAnalyses run(Module& module, ModuleAnalysisManager&) {
        SmallPtrSet<Constant*, 32> seen;
        SmallVector<ConstantExpr*> literals;
        SmallVector<CastInst*> casts;
        auto visit = [&](auto&& self, Value* v) -> void {
            auto* c = dyn_cast<Constant>(v);
            if (!c || isa<GlobalValue>(c) || !c->getNumOperands() || !seen.insert(c).second)
                return;
            if (auto* e = dyn_cast<ConstantExpr>(c); e && e->getOpcode() == Instruction::IntToPtr) {
                if (auto* n = dyn_cast<ConstantInt>(e->getOperand(0)); n && n->getBitWidth() <= 64 &&
                                                                       n->getZExtValue() >= aom::mac::guard &&
                                                                       n->getZExtValue() < aom::mac::span)
                    literals.push_back(e);
            }
            for (auto& op : c->operands())
                self(self, op.get());
        };
        for (auto& global : module.globals())
            if (global.hasInitializer())
                visit(visit, global.getInitializer());
        for (auto& f : module)
            for (auto& block : f)
                for (auto& inst : block) {
                    for (auto& op : inst.operands())
                        visit(visit, op.get());
                    if (isa<IntToPtrInst>(inst) || isa<PtrToIntInst>(inst))
                        casts.push_back(cast<CastInst>(&inst));
                }
        IRBuilder<> b(module.getContext());
        for (auto* e : literals) {
            auto address = cast<ConstantInt>(e->getOperand(0))->getZExtValue();
            e->replaceAllUsesWith(ConstantExpr::getIntToPtr(b.getInt64(aom::mac::window + address), e->getType()));
        }
        for (auto* cast : casts) {
            b.SetInsertPoint(cast);
            auto* value = cast->getOperand(0);
            Value* replacement;
            if (isa<IntToPtrInst>(cast)) {
                auto* n = b.CreateZExtOrTrunc(value, b.getInt64Ty());
                auto* low = b.CreateICmpULT(b.CreateSub(n, b.getInt64(aom::mac::guard)),
                                            b.getInt64(aom::mac::span - aom::mac::guard));
                replacement = b.CreateIntToPtr(b.CreateSelect(low, b.CreateAdd(n, b.getInt64(aom::mac::window)), n),
                                               cast->getType());
            } else {
                if (cast->getType()->getIntegerBitWidth() <= 32)
                    continue;
                auto* n = b.CreatePtrToInt(value, b.getInt64Ty());
                auto* offset = b.CreateSub(n, b.getInt64(aom::mac::window));
                auto* mapped = b.CreateICmpULT(offset, b.getInt64(aom::mac::span));
                replacement = b.CreateZExtOrTrunc(b.CreateSelect(mapped, offset, n), cast->getType());
            }
            cast->replaceAllUsesWith(replacement);
            cast->eraseFromParent();
        }
        return PreservedAnalyses::none();
    }
};
}

extern "C" LLVM_ATTRIBUTE_WEAK PassPluginLibraryInfo llvmGetPassPluginInfo() {
    return {LLVM_PLUGIN_API_VERSION, "macOS game addresses", LLVM_VERSION_STRING, [](PassBuilder& builder) {
                builder.registerPipelineStartEPCallback(
                    [](ModulePassManager& passes, OptimizationLevel) { passes.addPass(AddressPass{}); });
            }};
}
