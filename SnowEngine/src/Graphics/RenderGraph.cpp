#include "RenderGraph.h"

#include <queue>
#include <unordered_map>

namespace SnowEngine::RenderGraph {
std::vector<PassID> RenderGraph::CullDeadPasses() {
    std::vector<b8> keep(mPasses.size(), false);
    std::vector<PassID> stack;

    for (const auto &pass : mPasses) {
        for (const auto &access : pass.ResourceAccesses) {
            if (mImportedResources.contains(access.Handle) &&
                (access.Usage == ResourceUsage::ColorAttachment ||
                 access.Usage == ResourceUsage::ComputeWrite)) {
                stack.push_back(pass.Id);
                keep[pass.Id] = true;
                break;
            }
        }
    }

    if (stack.empty() && !mPasses.empty()) {
        stack.push_back(mPasses.back().Id);
        keep[mPasses.back().Id] = true;
    }

    while (!stack.empty()) {
        PassID current = stack.back();
        stack.pop_back();

        for (const auto &access : mPasses[current].ResourceAccesses) {
            PassID producer = GetTextureProducer(access.Handle);

            if (producer != static_cast<PassID>(-1) && !keep[producer]) {
                keep[producer] = true;
                stack.push_back(producer);
            }
        }
    }

    std::vector<PassID> livePasses;
    for (PassID i = 0; i < static_cast<PassID>(mPasses.size()); ++i) {
        if (keep[i]) {
            livePasses.push_back(i);
        }
    }

    return livePasses;
}

std::vector<PassID>
RenderGraph::TopologicalSort(const std::vector<PassID> &passes) {
    std::vector<PassID> sorted;
    std::unordered_map<PassID, u32> inDegree;
    std::unordered_map<PassID, std::vector<PassID>> adjList;

    for (const auto &passId : passes) {
        inDegree[passId] = 0;
    }

    for (const auto &passId : passes) {
        for (PassID consumer : mPasses[passId].Consumers) {
            if (inDegree.contains(consumer)) {
                adjList[passId].push_back(consumer);
                inDegree[consumer]++;
            }
        }
    }

    std::queue<PassID> zeroInDegree;
    for (const auto &[id, degree] : inDegree) {
        if (degree == 0) {
            zeroInDegree.push(id);
        }
    }

    while (!zeroInDegree.empty()) {
        PassID current = zeroInDegree.front();
        zeroInDegree.pop();
        sorted.push_back(current);

        for (PassID neighbor : adjList[current]) {
            inDegree[neighbor]--;
            if (inDegree[neighbor] == 0) {
                zeroInDegree.push(neighbor);
            }
        }
    }

    return sorted;
}
} // namespace SnowEngine::RenderGraph