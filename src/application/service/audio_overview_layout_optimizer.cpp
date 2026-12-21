// This file is part of Noteahead.
// Copyright (C) 2026 Jussi Lind <jussi.lind@iki.fi>
//
// Noteahead is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
// Noteahead is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Noteahead. If not, see <http://www.gnu.org/licenses/>.

#include "audio_overview_layout_optimizer.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <random>
#include <utility>
#include <vector>

namespace noteahead {

namespace {

double edgeWeight(AudioOverviewService::EdgeKind kind)
{
    switch (kind) {
    case AudioOverviewService::EdgeKind::SubMixerMember:
        return 3.0;
    case AudioOverviewService::EdgeKind::Modulation:
        return 2.5;
    case AudioOverviewService::EdgeKind::Send:
        return 2.0;
    case AudioOverviewService::EdgeKind::Sidechain:
        return 1.5;
    case AudioOverviewService::EdgeKind::DirectOut:
        return 0.6;
    }
    return 1.0;
}

double orientation(double ax, double ay, double bx, double by, double cx, double cy)
{
    return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
}

bool segmentsCross(double ax, double ay, double bx, double by, double cx, double cy, double dx, double dy)
{
    constexpr double Eps { 1e-9 };
    const double d1 { orientation(ax, ay, bx, by, cx, cy) };
    const double d2 { orientation(ax, ay, bx, by, dx, dy) };
    const double d3 { orientation(cx, cy, dx, dy, ax, ay) };
    const double d4 { orientation(cx, cy, dx, dy, bx, by) };
    return ((d1 > Eps && d2 < -Eps) || (d1 < -Eps && d2 > Eps))
      && ((d3 > Eps && d4 < -Eps) || (d3 < -Eps && d4 > Eps));
}

struct EdgeInfo
{
    size_t from { 0 };
    size_t to { 0 };
    size_t xFrom { 0 };
    size_t xTo { 0 };
    double weight { 1.0 };
};

struct SwapGroup
{
    //! Fixed node indices in initial rack/row order (used for tie-breaking).
    std::vector<size_t> initialNodes;
    //! Node indices ordered by current slot position.
    std::vector<size_t> order;
    //! Sorted row coordinates owned by this group.
    std::vector<int> rowSlots;
};

} // namespace

AudioOverviewLayoutOptimizer::OptimizationInfo AudioOverviewLayoutOptimizer::optimize(AudioOverviewService::Graph & graph)
{
    const size_t nodeCount { graph.nodes.size() };
    if (nodeCount == 0) {
        return {};
    }

    // Build sorted dense column indices and per-column row bounds matching the renderer.
    std::map<int, std::pair<int, int>> colRange;
    std::map<int, std::vector<size_t>> rawColNodes;
    for (size_t i = 0; i < nodeCount; i++) {
        const auto & node { graph.nodes[i] };
        rawColNodes[node.column].push_back(i);
        if (const auto it { colRange.find(node.column) }; it != colRange.end()) {
            it->second.first = std::min(it->second.first, node.row);
            it->second.second = std::max(it->second.second, node.row);
        } else {
            colRange[node.column] = { node.row, node.row };
        }
    }

    std::map<int, size_t> colToRank;
    std::vector<int> colBaseRow;
    std::vector<int> colRowCount;
    std::vector<std::vector<size_t>> colNodes;
    int maxRows { 0 };
    for (const auto & [col, range] : colRange) {
        const size_t rank { colBaseRow.size() };
        colToRank[col] = rank;
        const int span { range.second - range.first + 1 };
        colBaseRow.push_back(range.first);
        colRowCount.push_back(span);
        colNodes.push_back(rawColNodes[col]);
        maxRows = std::max(maxRows, span);
    }

    std::vector<size_t> nodeColRank(nodeCount, 0);
    std::vector<int> initialRows(nodeCount, 0);
    for (size_t i = 0; i < nodeCount; i++) {
        nodeColRank[i] = colToRank[graph.nodes[i].column];
        initialRows[i] = graph.nodes[i].row;
    }

    std::vector<double> colCenterOffset(colRowCount.size(), 0.0);
    for (size_t c = 0; c < colRowCount.size(); c++) {
        colCenterOffset[c] = static_cast<double>(maxRows - colRowCount[c]) * 0.5;
    }

    const auto nodeY = [&](size_t u, const std::vector<int> & rows) -> double {
        const size_t c { nodeColRank[u] };
        return colCenterOffset[c] + static_cast<double>(rows[u] - colBaseRow[c]);
    };

    // Partition movable nodes into (column, band) swap groups so SubMixers stay above SendEffects.
    std::map<std::pair<int, int>, std::vector<size_t>> groupedIndices;
    for (size_t i = 0; i < nodeCount; i++) {
        const auto & node { graph.nodes[i] };
        if (node.kind == AudioOverviewService::NodeKind::Master) {
            continue;
        }
        const int band { node.kind == AudioOverviewService::NodeKind::SendEffect ? 1 : 0 };
        groupedIndices[{ node.column, band }].push_back(i);
    }

    std::vector<SwapGroup> groups;
    size_t movableCount { 0 };
    for (auto & [key, indices] : groupedIndices) {
        (void)key;
        if (indices.size() < 2) {
            continue;
        }
        std::ranges::sort(indices, [&](size_t lhs, size_t rhs) {
            return initialRows[lhs] < initialRows[rhs];
        });
        SwapGroup group;
        group.initialNodes = indices;
        group.order = indices;
        group.rowSlots.reserve(indices.size());
        for (const size_t idx : indices) {
            group.rowSlots.push_back(initialRows[idx]);
        }
        std::ranges::sort(group.rowSlots);
        movableCount += indices.size();
        groups.push_back(std::move(group));
    }

    std::vector<EdgeInfo> validEdges;
    std::vector<EdgeInfo> crossableEdges;
    validEdges.reserve(graph.edges.size());
    crossableEdges.reserve(graph.edges.size());
    for (const auto & edge : graph.edges) {
        if (edge.fromNode < 0 || edge.toNode < 0) {
            continue;
        }
        const auto u { static_cast<size_t>(edge.fromNode) };
        const auto v { static_cast<size_t>(edge.toNode) };
        if (u >= nodeCount || v >= nodeCount || u == v) {
            continue;
        }
        const EdgeInfo info { u, v, nodeColRank[u], nodeColRank[v], edgeWeight(edge.kind) };
        validEdges.push_back(info);
        if (info.xFrom != info.xTo) {
            crossableEdges.push_back(info);
        }
    }

    const auto calculateCost = [&](const std::vector<int> & rows) -> double {
        double cost { 0.0 };

        // 1. Weighted vertical wire distance
        for (const auto & e : validEdges) {
            const double dy { std::abs(nodeY(e.to, rows) - nodeY(e.from, rows)) };
            cost += e.weight * (dy + 0.35 * dy * dy);
        }

        // 2. 2D edge crossings
        constexpr double CrossingWeight { 6.0 };
        for (size_t i = 0; i < crossableEdges.size(); i++) {
            const auto & e1 { crossableEdges[i] };
            const size_t x1a { std::min(e1.xFrom, e1.xTo) };
            const size_t x1b { std::max(e1.xFrom, e1.xTo) };
            const double y1a { e1.xFrom < e1.xTo ? nodeY(e1.from, rows) : nodeY(e1.to, rows) };
            const double y1b { e1.xFrom < e1.xTo ? nodeY(e1.to, rows) : nodeY(e1.from, rows) };
            for (size_t j = i + 1; j < crossableEdges.size(); j++) {
                const auto & e2 { crossableEdges[j] };
                if (e1.from == e2.from || e1.from == e2.to || e1.to == e2.from || e1.to == e2.to) {
                    continue;
                }
                const size_t x2a { std::min(e2.xFrom, e2.xTo) };
                const size_t x2b { std::max(e2.xFrom, e2.xTo) };
                if (std::max(x1a, x2a) > std::min(x1b, x2b)) {
                    continue;
                }
                const double y2a { e2.xFrom < e2.xTo ? nodeY(e2.from, rows) : nodeY(e2.to, rows) };
                const double y2b { e2.xFrom < e2.xTo ? nodeY(e2.to, rows) : nodeY(e2.from, rows) };
                if (x1a == x2a && x1b == x2b) {
                    if ((y1a - y2a) * (y1b - y2b) < -1e-9) {
                        cost += CrossingWeight;
                    }
                } else if (segmentsCross(static_cast<double>(x1a), y1a, static_cast<double>(x1b), y1b,
                                         static_cast<double>(x2a), y2a, static_cast<double>(x2b), y2b)) {
                    cost += CrossingWeight;
                }
            }
        }

        // 3. Intermediate-column box overlap
        constexpr double BoxOverlapWeight { 2.0 };
        for (const auto & e : crossableEdges) {
            const size_t xLeft { std::min(e.xFrom, e.xTo) };
            const size_t xRight { std::max(e.xFrom, e.xTo) };
            if (xRight <= xLeft + 1) {
                continue;
            }
            const double yLeft { e.xFrom < e.xTo ? nodeY(e.from, rows) : nodeY(e.to, rows) };
            const double yRight { e.xFrom < e.xTo ? nodeY(e.to, rows) : nodeY(e.from, rows) };
            const double span { static_cast<double>(xRight - xLeft) };
            for (size_t c = xLeft + 1; c < xRight; c++) {
                const double t { static_cast<double>(c - xLeft) / span };
                const double yMid { yLeft + (yRight - yLeft) * t };
                for (const size_t k : colNodes[c]) {
                    if (std::abs(yMid - nodeY(k, rows)) < 0.45) {
                        cost += BoxOverlapWeight;
                    }
                }
            }
        }

        // 4. Gentle rack-order tie-breaker for symmetric / unconnected devices
        for (const auto & group : groups) {
            for (size_t i = 0; i < group.initialNodes.size(); i++) {
                const size_t a { group.initialNodes[i] };
                cost += 0.01 * static_cast<double>(std::abs(rows[a] - initialRows[a]));
                for (size_t j = i + 1; j < group.initialNodes.size(); j++) {
                    const size_t b { group.initialNodes[j] };
                    if (initialRows[a] < initialRows[b] && rows[a] > rows[b]) {
                        cost += 0.02;
                    }
                }
            }
        }

        return cost;
    };

    const double initialCost { calculateCost(initialRows) };
    if (groups.empty()) {
        return { initialCost, initialCost, 0 };
    }

    auto rows { initialRows };
    double currentCost { initialCost };
    auto bestRows { initialRows };
    double bestCost { initialCost };
    size_t acceptedMoves { 0 };

    const auto syncGroupRows = [&rows](const SwapGroup & group, size_t lo, size_t hi) {
        for (size_t k = lo; k <= hi; k++) {
            rows[group.order[k]] = group.rowSlots[k];
        }
    };

    // Build weighted group selection table proportional to group size.
    std::vector<size_t> groupPickTable;
    for (size_t gi = 0; gi < groups.size(); gi++) {
        for (size_t w = 0; w < groups[gi].order.size(); w++) {
            groupPickTable.push_back(gi);
        }
    }

    // Deterministic simulated annealing (Heimer-style cooling & slice schedule)
    std::mt19937 rng { 42 };
    std::uniform_int_distribution<size_t> groupDist { 0, groupPickTable.size() - 1 };
    std::uniform_real_distribution<double> uniDist { 0.0, 1.0 };

    constexpr double t0 { 12.0 };
    constexpr double t1 { 0.02 };
    constexpr double cooling { 0.75 };
    constexpr size_t stuckLimit { 2 };
    constexpr double stuckTh { 0.005 };
    const size_t sliceSize { std::max<size_t>(32, movableCount * 16) };

    double tC { t0 };
    while (tC > t1 && currentCost > 0.0) {
        size_t stuckCounter { 0 };
        do {
            const double sliceCost { currentCost };
            for (size_t iter = 0; iter < sliceSize; iter++) {
                auto & group { groups[groupPickTable[groupDist(rng)]] };
                std::uniform_int_distribution<size_t> posDist { 0, group.order.size() - 1 };
                const size_t p { posDist(rng) };
                size_t q { posDist(rng) };
                if (q == p) {
                    q = (p + 1) % group.order.size();
                }

                const bool isShift { uniDist(rng) >= 0.70 };
                const size_t lo { std::min(p, q) };
                const size_t hi { std::max(p, q) };

                if (isShift) {
                    if (p < q) {
                        std::rotate(group.order.begin() + static_cast<ptrdiff_t>(p),
                                    group.order.begin() + static_cast<ptrdiff_t>(p + 1),
                                    group.order.begin() + static_cast<ptrdiff_t>(q + 1));
                    } else {
                        std::rotate(group.order.begin() + static_cast<ptrdiff_t>(q),
                                    group.order.begin() + static_cast<ptrdiff_t>(p),
                                    group.order.begin() + static_cast<ptrdiff_t>(p + 1));
                    }
                    syncGroupRows(group, lo, hi);
                } else {
                    std::swap(group.order[p], group.order[q]);
                    rows[group.order[p]] = group.rowSlots[p];
                    rows[group.order[q]] = group.rowSlots[q];
                }

                const double newCost { calculateCost(rows) };
                const double delta { newCost - currentCost };
                if (delta <= 0.0 || uniDist(rng) < std::exp(-delta / tC)) {
                    currentCost = newCost;
                    acceptedMoves++;
                    if (currentCost < bestCost) {
                        bestCost = currentCost;
                        bestRows = rows;
                    }
                } else {
                    if (isShift) {
                        if (p < q) {
                            std::rotate(group.order.begin() + static_cast<ptrdiff_t>(p),
                                        group.order.begin() + static_cast<ptrdiff_t>(q),
                                        group.order.begin() + static_cast<ptrdiff_t>(q + 1));
                        } else {
                            std::rotate(group.order.begin() + static_cast<ptrdiff_t>(q),
                                        group.order.begin() + static_cast<ptrdiff_t>(q + 1),
                                        group.order.begin() + static_cast<ptrdiff_t>(p + 1));
                        }
                        syncGroupRows(group, lo, hi);
                    } else {
                        std::swap(group.order[p], group.order[q]);
                        rows[group.order[p]] = group.rowSlots[p];
                        rows[group.order[q]] = group.rowSlots[q];
                    }
                }
            }
            const double relGain { sliceCost > 1e-9 ? (sliceCost - currentCost) / sliceCost : 0.0 };
            stuckCounter = relGain < stuckTh ? stuckCounter + 1 : 0;
        } while (stuckCounter < stuckLimit);

        tC *= cooling;
    }

    // Restore best SA solution and sync group orders before greedy deterministic polish
    rows = bestRows;
    for (auto & group : groups) {
        std::ranges::sort(group.order, [&](size_t lhs, size_t rhs) {
            return rows[lhs] < rows[rhs];
        });
    }

    // Post-annealing deterministic pairwise-swap hill climb
    bool improved { true };
    while (improved) {
        improved = false;
        for (auto & group : groups) {
            for (size_t i = 0; i < group.order.size(); i++) {
                for (size_t j = i + 1; j < group.order.size(); j++) {
                    std::swap(group.order[i], group.order[j]);
                    rows[group.order[i]] = group.rowSlots[i];
                    rows[group.order[j]] = group.rowSlots[j];

                    const double candidateCost { calculateCost(rows) };
                    if (candidateCost + 1e-9 < bestCost) {
                        bestCost = candidateCost;
                        bestRows = rows;
                        improved = true;
                        acceptedMoves++;
                    } else {
                        std::swap(group.order[i], group.order[j]);
                        rows[group.order[i]] = group.rowSlots[i];
                        rows[group.order[j]] = group.rowSlots[j];
                    }
                }
            }
        }
    }

    for (size_t i = 0; i < nodeCount; i++) {
        graph.nodes[i].row = bestRows[i];
    }

    return { initialCost, bestCost, acceptedMoves };
}

} // namespace noteahead
