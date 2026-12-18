#include "MemoryPool.h"

#include "Core/Application.h"
#include "Graphics/Renderer/RenderDevice.h"

namespace SnowEngine {
std::shared_ptr<MemoryPool> MemoryPool::CreateDynamic(u64 blockSize) {
    return Application::Get()->GetRenderDevice()->CreateDynamicMemoryPool(
        blockSize);
}

std::shared_ptr<MemoryPool> MemoryPool::CreateStatic(u64 blockSize) {
    return Application::Get()->GetRenderDevice()->CreateStaticMemoryPool(
        blockSize);
}

std::shared_ptr<MemoryPool> MemoryPool::CreateStaticImage(u64 blockSize) {
    return Application::Get()->GetRenderDevice()->CreateStaticImageMemoryPool(
        blockSize);
}

std::shared_ptr<VirtualBuffer>
VirtualBuffer::Create(const std::shared_ptr<MemoryPool> &pool, u64 capacity,
                      const std::string &debugName) {
    return Application::Get()->GetRenderDevice()->CreateVirtualBuffer(
        pool, capacity, debugName);
}

std::shared_ptr<ImageHeap>
ImageHeap::Create(u64 size, const std::shared_ptr<MemoryPool> &pool,
                  u32 memoryTypeBits) {
    return Application::Get()->GetRenderDevice()->CreateImageHeap(
        size, pool, memoryTypeBits);
}
} // namespace SnowEngine
