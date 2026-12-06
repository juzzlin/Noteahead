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

#include "reduction_averager.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace noteahead {

namespace {
const double silenceFloor = std::pow(10.0, ReductionAverager::SilenceFloorDb / 20.0);
} // namespace

ReductionAverager::ReductionAverager(const ReductionAverager & other)
{
    *this = other;
}

ReductionAverager & ReductionAverager::operator=(const ReductionAverager & other)
{
    if (this != &other) {
        m_chunkSums = other.m_chunkSums;
        m_chunkSampleCounts = other.m_chunkSampleCounts;
        m_nextChunk = other.m_nextChunk;
        m_chunkSum = other.m_chunkSum;
        m_chunkSampleCount = other.m_chunkSampleCount;
        m_chunkLength = other.m_chunkLength;
        m_quietSum = other.m_quietSum;
        m_quietLength = other.m_quietLength;
        m_holdLength = other.m_holdLength;
        m_sampleRate = other.m_sampleRate;
        m_averageDb.store(other.averageDb(), std::memory_order_relaxed);
    }
    return *this;
}

void ReductionAverager::setSampleRate(double sampleRate)
{
    if (sampleRate <= 0.0 || sampleRate == m_sampleRate) {
        return;
    }
    m_sampleRate = sampleRate;
    m_chunkLength = std::max(1u, static_cast<uint32_t>(std::lround(sampleRate * ChunkSeconds)));
    m_holdLength = static_cast<uint32_t>(std::lround(sampleRate * SilenceHoldSeconds));
    reset();
}

void ReductionAverager::add(double inputLevel, double reductionDb)
{
    if (m_chunkLength == 0) {
        return;
    }

    const double reduction = std::min(reductionDb, 0.0);
    if (std::abs(inputLevel) < silenceFloor) {
        if (m_quietLength < m_holdLength) {
            m_quietSum += reduction;
        }
        m_quietLength = std::min(m_quietLength, m_holdLength) + 1;
        return;
    }

    if (m_quietLength > 0) {
        if (m_quietLength <= m_holdLength) {
            count(m_quietSum, m_quietLength);
        }
        m_quietSum = 0.0;
        m_quietLength = 0;
    }
    count(reduction, 1);
}

void ReductionAverager::count(double reductionDbSum, uint32_t sampleCount)
{
    m_chunkSum += reductionDbSum;
    m_chunkSampleCount += sampleCount;
    if (m_chunkSampleCount < m_chunkLength) {
        return;
    }

    m_chunkSums[m_nextChunk] = m_chunkSum;
    m_chunkSampleCounts[m_nextChunk] = m_chunkSampleCount;
    m_nextChunk = (m_nextChunk + 1) % WindowChunkCount;
    m_chunkSum = 0.0;
    m_chunkSampleCount = 0;

    // Summed afresh rather than kept running, so that rounding cannot pile up over a long session
    const double windowSum = std::accumulate(m_chunkSums.begin(), m_chunkSums.end(), 0.0);
    const auto windowSampleCount = std::accumulate(m_chunkSampleCounts.begin(), m_chunkSampleCounts.end(), uint64_t { 0 });
    m_averageDb.store(static_cast<float>(windowSum / static_cast<double>(windowSampleCount)), std::memory_order_relaxed);
}

float ReductionAverager::averageDb() const
{
    return m_averageDb.load(std::memory_order_relaxed);
}

void ReductionAverager::reset()
{
    m_chunkSums.fill(0.0);
    m_chunkSampleCounts.fill(0);
    m_nextChunk = 0;
    m_chunkSum = 0.0;
    m_chunkSampleCount = 0;
    m_quietSum = 0.0;
    m_quietLength = 0;
    m_averageDb.store(0.0f, std::memory_order_relaxed);
}

} // namespace noteahead
