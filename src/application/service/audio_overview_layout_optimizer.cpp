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

struct Move
{
    size_t groupIndex { 0 };
    size_t fromPos { 0 };
    size_t toPos { 0 };
    bool isShift { false };
};

struct SearchState
{
    std::vector<int> rows;
    double currentCost { 0.0 };
    std::vector<int> bestRows;
    double bestCost { 0.0 };
    size_t acceptedMoves { 0 };
};

class Optimizer
{
public:
    explicit Optimizer(const AudioOverviewService::Graph & graph)
      : m_nodeCount { graph.nodes.size() }
    {
        if (m_nodeCount == 0) {
            return;
        }
        buildColumnMetrics(graph);
        buildSwapGroups(graph);
        buildEdges(graph);
    }

    AudioOverviewLayoutOptimizer::OptimizationInfo run(AudioOverviewService::Graph & graph)
    {
        if (m_nodeCount == 0) {
            return {};
        }

        const double initialCost { calculateCost(m_initialRows) };
        if (m_groups.empty()) {
            return { initialCost, initialCost, 0 };
        }

        SearchState state { m_initialRows, initialCost, m_initialRows, initialCost, 0 };
        runSimulatedAnnealing(state);
        polishWithGreedySwaps(state);

        for (size_t i = 0; i < m_nodeCount; i++) {
            graph.nodes[i].row = state.bestRows[i];
        }

        return { initialCost, state.bestCost, state.acceptedMoves };
    }

private:
    void buildColumnMetrics(const AudioOverviewService::Graph & graph)
    {
        std::map<int, std::pair<int, int>> colRange;
        std::map<int, std::vector<size_t>> rawColNodes;
        for (size_t i = 0; i < m_nodeCount; i++) {
            const auto & node { graph.nodes[i] };
            rawColNodes[node.column].push_back(i);
            if (const auto it { colRange.find(node.column) }; it != colRange.end()) {
                it->second.first = std::min(it->second.first, node.row);
                it->second.second = std::max(it->second.second, node.row);
            } else {
                colRange[node.column] = { node.row, node.row };
            }
        }

        std::vector<int> colRowCount;
        int maxRows { 0 };
        for (const auto & [col, range] : colRange) {
            m_colToRank[col] = m_colBaseRow.size();
            const int span { range.second - range.first + 1 };
            m_colBaseRow.push_back(range.first);
            colRowCount.push_back(span);
            m_colNodes.push_back(rawColNodes[col]);
            maxRows = std::max(maxRows, span);
        }

        m_nodeColRank.assign(m_nodeCount, 0);
        m_initialRows.assign(m_nodeCount, 0);
        for (size_t i = 0; i < m_nodeCount; i++) {
            m_nodeColRank[i] = m_colToRank[graph.nodes[i].column];
            m_initialRows[i] = graph.nodes[i].row;
        }

        m_colCenterOffset.assign(colRowCount.size(), 0.0);
        for (size_t c = 0; c < colRowCount.size(); c++) {
            m_colCenterOffset[c] = static_cast<double>(maxRows - colRowCount[c]) * 0.5;
        }
    }

    void buildSwapGroups(const AudioOverviewService::Graph & graph)
    {
        // Keep SubMixers above SendEffects in shared columns by separating them into bands.
        std::map<std::pair<int, int>, std::vector<size_t>> groupedIndices;
        for (size_t i = 0; i < m_nodeCount; i++) {
            const auto & node { graph.nodes[i] };
            if (node.kind == AudioOverviewService::NodeKind::Master) {
                continue;
            }
            const int band { node.kind == AudioOverviewService::NodeKind::SendEffect ? 1 : 0 };
            groupedIndices[{ node.column, band }].push_back(i);
        }

        for (auto & [key, indices] : groupedIndices) {
            (void)key;
            if (indices.size() < 2) {
                continue;
            }
            std::ranges::sort(indices, [&](size_t lhs, size_t rhs) {
                return m_initialRows[lhs] < m_initialRows[rhs];
            });
            SwapGroup group;
            group.initialNodes = indices;
            group.order = indices;
            group.rowSlots.reserve(indices.size());
            for (const size_t idx : indices) {
                group.rowSlots.push_back(m_initialRows[idx]);
            }
            std::ranges::sort(group.rowSlots);
            m_movableCount += indices.size();
            m_groups.push_back(std::move(group));
        }
    }

    void buildEdges(const AudioOverviewService::Graph & graph)
    {
        m_validEdges.reserve(graph.edges.size());
        m_crossableEdges.reserve(graph.edges.size());
        for (const auto & edge : graph.edges) {
            if (edge.fromNode < 0 || edge.toNode < 0) {
                continue;
            }
            const auto u { static_cast<size_t>(edge.fromNode) };
            const auto v { static_cast<size_t>(edge.toNode) };
            if (u >= m_nodeCount || v >= m_nodeCount || u == v) {
                continue;
            }
            const EdgeInfo info { u, v, m_nodeColRank[u], m_nodeColRank[v], edgeWeight(edge.kind) };
            m_validEdges.push_back(info);
            if (info.xFrom != info.xTo) {
                m_crossableEdges.push_back(info);
            }
        }
    }

    std::vector<size_t> buildGroupPickTable() const
    {
        std::vector<size_t> table;
        for (size_t gi = 0; gi < m_groups.size(); gi++) {
            for (size_t w = 0; w < m_groups[gi].order.size(); w++) {
                table.push_back(gi);
            }
        }
        return table;
    }

    double nodeY(size_t u, const std::vector<int> & rows) const
    {
        const size_t c { m_nodeColRank[u] };
        return m_colCenterOffset[c] + static_cast<double>(rows[u] - m_colBaseRow[c]);
    }

    double edgeDistanceCost(const std::vector<int> & rows) const
    {
        double cost { 0.0 };
        for (const auto & e : m_validEdges) {
            const double dy { std::abs(nodeY(e.to, rows) - nodeY(e.from, rows)) };
            cost += e.weight * (dy + 0.35 * dy * dy);
        }
        return cost;
    }

    double edgeCrossingCost(const std::vector<int> & rows) const
    {
        constexpr double CrossingWeight { 6.0 };
        double cost { 0.0 };
        for (size_t i = 0; i < m_crossableEdges.size(); i++) {
            const auto & e1 { m_crossableEdges[i] };
            const size_t x1a { std::min(e1.xFrom, e1.xTo) };
            const size_t x1b { std::max(e1.xFrom, e1.xTo) };
            const double y1a { e1.xFrom < e1.xTo ? nodeY(e1.from, rows) : nodeY(e1.to, rows) };
            const double y1b { e1.xFrom < e1.xTo ? nodeY(e1.to, rows) : nodeY(e1.from, rows) };
            for (size_t j = i + 1; j < m_crossableEdges.size(); j++) {
                const auto & e2 { m_crossableEdges[j] };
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
        return cost;
    }

    double boxOverlapCost(const std::vector<int> & rows) const
    {
        constexpr double BoxOverlapWeight { 2.0 };
        double cost { 0.0 };
        for (const auto & e : m_crossableEdges) {
            const size_t xLeft { std::min(e.xFrom, e.xTo) };
            const size_t xRight { std::max(e.xFrom, e.xTo) };
            if (xRight <= xLeft + 1) {
                continue;
            }
            const double yLeft { e.xFrom < e.xTo ? nodeY(e.from, rows) : nodeY(e.to, rows) };
            const double yRight { e.xFrom < e.xTo ? nodeY(e.to, rows) : nodeY(e.from, rows) };
            const double span { static_cast<double>(xRight - xLeft) };
            for (size_t c = xLeft + 1; c < xRight; c++) {
                const double yMid { yLeft + (yRight - yLeft) * (static_cast<double>(c - xLeft) / span) };
                for (const size_t k : m_colNodes[c]) {
                    if (std::abs(yMid - nodeY(k, rows)) < 0.45) {
                        cost += BoxOverlapWeight;
                    }
                }
            }
        }
        return cost;
    }

    double rackOrderTieBreakCost(const std::vector<int> & rows) const
    {
        double cost { 0.0 };
        for (const auto & group : m_groups) {
            for (size_t i = 0; i < group.initialNodes.size(); i++) {
                const size_t a { group.initialNodes[i] };
                cost += 0.01 * static_cast<double>(std::abs(rows[a] - m_initialRows[a]));
                for (size_t j = i + 1; j < group.initialNodes.size(); j++) {
                    const size_t b { group.initialNodes[j] };
                    if (m_initialRows[a] < m_initialRows[b] && rows[a] > rows[b]) {
                        cost += 0.02;
                    }
                }
            }
        }
        return cost;
    }

    double calculateCost(const std::vector<int> & rows) const
    {
        return edgeDistanceCost(rows)
          + edgeCrossingCost(rows)
          + boxOverlapCost(rows)
          + rackOrderTieBreakCost(rows);
    }

    static void syncGroupRows(const SwapGroup & group, size_t lo, size_t hi, std::vector<int> & rows)
    {
        for (size_t k = lo; k <= hi; k++) {
            rows[group.order[k]] = group.rowSlots[k];
        }
    }

    Move planMove(std::mt19937 & rng, const std::vector<size_t> & groupPickTable) const
    {
        std::uniform_int_distribution<size_t> groupDist { 0, groupPickTable.size() - 1 };
        const size_t groupIndex { groupPickTable[groupDist(rng)] };
        const auto & group { m_groups[groupIndex] };

        std::uniform_int_distribution<size_t> posDist { 0, group.order.size() - 1 };
        const size_t p { posDist(rng) };
        size_t q { posDist(rng) };
        if (q == p) {
            q = (p + 1) % group.order.size();
        }

        std::uniform_real_distribution<double> uniDist { 0.0, 1.0 };
        const bool isShift { uniDist(rng) >= 0.70 };
        return { groupIndex, p, q, isShift };
    }

    void applyMove(const Move & move, std::vector<int> & rows)
    {
        auto & group { m_groups[move.groupIndex] };
        const size_t p { move.fromPos };
        const size_t q { move.toPos };
        if (move.isShift) {
            if (p < q) {
                std::rotate(group.order.begin() + static_cast<ptrdiff_t>(p),
                            group.order.begin() + static_cast<ptrdiff_t>(p + 1),
                            group.order.begin() + static_cast<ptrdiff_t>(q + 1));
            } else {
                std::rotate(group.order.begin() + static_cast<ptrdiff_t>(q),
                            group.order.begin() + static_cast<ptrdiff_t>(p),
                            group.order.begin() + static_cast<ptrdiff_t>(p + 1));
            }
            syncGroupRows(group, std::min(p, q), std::max(p, q), rows);
        } else {
            std::swap(group.order[p], group.order[q]);
            rows[group.order[p]] = group.rowSlots[p];
            rows[group.order[q]] = group.rowSlots[q];
        }
    }

    void undoMove(const Move & move, std::vector<int> & rows)
    {
        applyMove({ move.groupIndex, move.toPos, move.fromPos, move.isShift }, rows);
    }

    void runSimulatedAnnealing(SearchState & state)
    {
        const auto groupPickTable { buildGroupPickTable() };
        std::mt19937 rng { 42 };
        std::uniform_real_distribution<double> uniDist { 0.0, 1.0 };

        constexpr double t0 { 12.0 };
        constexpr double t1 { 0.02 };
        constexpr double cooling { 0.75 };
        constexpr size_t stuckLimit { 2 };
        constexpr double stuckTh { 0.005 };
        const size_t sliceSize { std::max<size_t>(32, m_movableCount * 16) };

        double tC { t0 };
        while (tC > t1 && state.currentCost > 0.0) {
            size_t stuckCounter { 0 };
            do {
                const double sliceCost { state.currentCost };
                for (size_t iter = 0; iter < sliceSize; iter++) {
                    const Move move { planMove(rng, groupPickTable) };
                    applyMove(move, state.rows);
                    const double newCost { calculateCost(state.rows) };
                    const double delta { newCost - state.currentCost };
                    if (delta <= 0.0 || uniDist(rng) < std::exp(-delta / tC)) {
                        state.currentCost = newCost;
                        state.acceptedMoves++;
                        if (state.currentCost < state.bestCost) {
                            state.bestCost = state.currentCost;
                            state.bestRows = state.rows;
                        }
                    } else {
                        undoMove(move, state.rows);
                    }
                }
                const double relGain { sliceCost > 1e-9 ? (sliceCost - state.currentCost) / sliceCost : 0.0 };
                stuckCounter = relGain < stuckTh ? stuckCounter + 1 : 0;
            } while (stuckCounter < stuckLimit);

            tC *= cooling;
        }
    }

    void polishWithGreedySwaps(SearchState & state)
    {
        state.rows = state.bestRows;
        for (auto & group : m_groups) {
            std::ranges::sort(group.order, [&](size_t lhs, size_t rhs) {
                return state.rows[lhs] < state.rows[rhs];
            });
        }

        bool improved { true };
        while (improved) {
            improved = false;
            for (size_t gi = 0; gi < m_groups.size(); gi++) {
                const size_t count { m_groups[gi].order.size() };
                for (size_t i = 0; i < count; i++) {
                    for (size_t j = i + 1; j < count; j++) {
                        const Move swapMove { gi, i, j, false };
                        applyMove(swapMove, state.rows);
                        const double candidateCost { calculateCost(state.rows) };
                        if (candidateCost + 1e-9 < state.bestCost) {
                            state.bestCost = candidateCost;
                            state.bestRows = state.rows;
                            improved = true;
                            state.acceptedMoves++;
                        } else {
                            undoMove(swapMove, state.rows);
                        }
                    }
                }
            }
        }
    }

    size_t m_nodeCount { 0 };
    std::map<int, size_t> m_colToRank;
    std::vector<int> m_colBaseRow;
    std::vector<double> m_colCenterOffset;
    std::vector<std::vector<size_t>> m_colNodes;
    std::vector<size_t> m_nodeColRank;
    std::vector<int> m_initialRows;
    std::vector<SwapGroup> m_groups;
    size_t m_movableCount { 0 };
    std::vector<EdgeInfo> m_validEdges;
    std::vector<EdgeInfo> m_crossableEdges;
};

} // namespace

namespace AudioOverviewLayoutOptimizer {

OptimizationInfo optimize(AudioOverviewService::Graph & graph)
{
    Optimizer optimizer { graph };
    return optimizer.run(graph);
}

} // namespace AudioOverviewLayoutOptimizer

} // namespace noteahead
