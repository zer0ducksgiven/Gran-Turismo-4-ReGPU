#pragma once
#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

// The allocations DRED knows of at a GPU page fault's address, the commonest first: "18 x a target's heap (type 25), 2 x ...".
// A count alone, as the log had, does not say what the GPU used after it was gone. (Node: D3D12_DRED_ALLOCATION_NODE1.)
template<class Node> std::string AllocationsText(const Node* head, size_t most = 6)
{
    std::map<std::pair<std::string, int>, int> kinds;
    for (const Node* n = head; n; n = n->pNext)
    {
        std::string name;
        if (n->ObjectNameA)
            name = n->ObjectNameA;
        else if (n->ObjectNameW)
            for (const wchar_t* c = n->ObjectNameW; *c; c++)
                name += *c >= 32 && *c < 127 ? char(*c) : '?';
        kinds[{ name.empty() ? "unnamed" : name, int(n->AllocationType) }]++;
    }
    std::vector<std::pair<int, std::string>> order;
    for (const auto& [kind, count] : kinds)
        order.push_back({ -count, std::to_string(count) + " x " + kind.first + " (type " + std::to_string(kind.second) + ")" });
    std::sort(order.begin(), order.end());
    std::string out;
    for (size_t k = 0; k < order.size() && k < most; k++)
        out += (k ? ", " : "") + order[k].second;
    if (order.size() > most)
        out += ", and " + std::to_string(order.size() - most) + " kinds more";
    return out;
}
