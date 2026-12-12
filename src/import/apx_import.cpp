#include "apx_import.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <unordered_map>
#include <vector>

namespace holdify::importing {
namespace {

constexpr uint32_t kChunkAtt3 = 0x33545441;
constexpr uint32_t kChunkPath = 0x48544150;
constexpr uint32_t kApxVersion = 8;
constexpr uint32_t kPathVersionV5 = 5;
constexpr uint16_t kAttemptVersionV1 = 1;
constexpr uint16_t kAttemptVersionV2 = 2;
constexpr uint32_t kMaxChunkSize = 256u * 1024u * 1024u;
constexpr uint32_t kMaxFrames = 10'000'000u;
constexpr uint32_t kMaxSessions = 100'000u;
constexpr uint32_t kMaxSessionItems = 1'000'000u;

struct Frame {
    double x = 0.0;
    double y = 0.0;
    double time = 0.0;
    bool hold = false;
};

struct Segment {
    int32_t ownerSerial = -1;
    int32_t p1Frames = 0;
    int32_t p2Frames = 0;
    double baseTimeOffset = 0.0;
    double localStartTime = 0.0;
    double localEndTime = 0.0;
};

struct Session {
    int32_t id = 0;
    std::vector<Segment> segments;
};

struct AttemptData {
    std::vector<Frame> p1;
    std::vector<Frame> p2;
};

class Reader {
public:
    explicit Reader(const std::vector<uint8_t>& bytes) : m_bytes(bytes) {}

    template <class T>
    bool read(T& value) {
        if (remaining() < sizeof(T)) return false;
        std::memcpy(&value, m_bytes.data() + m_position, sizeof(T));
        m_position += sizeof(T);
        return true;
    }

    bool readBytes(size_t count, const uint8_t*& data) {
        if (remaining() < count) return false;
        data = m_bytes.data() + m_position;
        m_position += count;
        return true;
    }

    bool skip(size_t count) {
        if (remaining() < count) return false;
        m_position += count;
        return true;
    }

    size_t remaining() const {
        return m_bytes.size() - m_position;
    }

    size_t position() const {
        return m_position;
    }

private:
    const std::vector<uint8_t>& m_bytes;
    size_t m_position = 0;
};

bool readTrack(
    Reader& reader,
    uint32_t count,
    std::vector<Frame>& frames
) {
    uint32_t byteSize = 0;
    if (!reader.read(byteSize) || byteSize > reader.remaining()) return false;
    const uint8_t* trackData = nullptr;
    if (!reader.readBytes(byteSize, trackData)) return false;
    std::vector<uint8_t> trackBytes(trackData, trackData + byteSize);
    Reader track(trackBytes);
    frames.reserve(count);

    int32_t xQ = 0;
    int32_t yQ = 0;
    int32_t rotationQ = 0;
    uint16_t vehicleQ = 1;
    uint16_t waveQ = 1;
    uint32_t timeQ = 0;
    uint8_t mode = 0;
    uint8_t flags = 0;

    for (uint32_t i = 0; i < count; ++i) {
        uint8_t tag = 0;
        if (!track.read(tag) || (tag & ~uint8_t(31))) return false;

        if (tag & 1u) {
            if (tag != 1u) return false;
            if (!track.read(xQ) || !track.read(yQ) || !track.read(rotationQ) ||
                !track.read(vehicleQ) || !track.read(waveQ) || !track.read(timeQ) ||
                !track.read(mode) || !track.read(flags)) return false;
        } else {
            int16_t dx = 0;
            int16_t dy = 0;
            int16_t drot = 0;
            uint16_t dt = 0;
            if (i == 0 || !track.read(dx) || !track.read(dy) ||
                !track.read(drot) || !track.read(dt)) return false;

            const int64_t nextX = int64_t(xQ) + dx;
            const int64_t nextY = int64_t(yQ) + dy;
            const int64_t nextRotation = int64_t(rotationQ) + drot;
            if (nextX < INT32_MIN || nextX > INT32_MAX ||
                nextY < INT32_MIN || nextY > INT32_MAX ||
                nextRotation < INT32_MIN || nextRotation > INT32_MAX ||
                dt > UINT32_MAX - timeQ) return false;

            xQ = static_cast<int32_t>(nextX);
            yQ = static_cast<int32_t>(nextY);
            rotationQ = static_cast<int32_t>(nextRotation);
            timeQ += dt;

            if ((tag & 2u) && !track.read(mode)) return false;
            if ((tag & 4u) && !track.read(flags)) return false;
            if ((tag & 8u) && !track.read(vehicleQ)) return false;
            if ((tag & 16u) && !track.read(waveQ)) return false;
        }

        if (mode > 8 || (flags & 0x80u)) return false;
        frames.push_back({
            static_cast<double>(xQ) / 64.0,
            static_cast<double>(yQ) / 64.0,
            static_cast<double>(timeQ) / 48000.0,
            (flags & (1u << 1)) != 0
        });
    }

    return track.remaining() == 0;
}

bool readAttempt(
    Reader& reader,
    uint32_t chunkSize,
    std::unordered_map<int32_t, AttemptData>& attempts
) {
    const size_t start = reader.position();
    uint32_t serial = 0;
    float startPercent = 0.0f;
    float endPercent = 0.0f;
    uint8_t flags = 0;
    uint8_t padding = 0;
    uint16_t streamVersion = 0;
    uint32_t p1Count = 0;
    uint32_t p2Count = 0;
    float startX = 0.0f;
    float startY = 0.0f;

    if (!reader.read(serial) || !reader.read(startPercent) || !reader.read(endPercent) ||
        !reader.read(flags) || !reader.read(padding) || !reader.read(streamVersion) ||
        !reader.read(p1Count) || !reader.read(p2Count) ||
        !reader.read(startX) || !reader.read(startY)) return false;

    if (serial >= uint32_t(INT32_MAX) || (flags & ~63u) ||
        !std::isfinite(startPercent) || !std::isfinite(endPercent) ||
        !std::isfinite(startX) || !std::isfinite(startY) ||
        p1Count > kMaxFrames || p2Count > kMaxFrames) return false;

    if (streamVersion == kAttemptVersionV1) {
        int32_t checkpointId = 0;
        double baseTimeOffset = 0.0;
        uint64_t seed = 0;
        if (!reader.read(checkpointId) || !reader.read(baseTimeOffset) || !reader.read(seed)) return false;
        if (!std::isfinite(baseTimeOffset)) return false;
    } else if (streamVersion == kAttemptVersionV2) {
        double baseTimeOffset = 0.0;
        uint64_t seed = 0;
        if (!reader.read(baseTimeOffset) || !reader.read(seed) || !std::isfinite(baseTimeOffset)) return false;
    } else {
        return false;
    }

    std::vector<Frame> p1;
    std::vector<Frame> p2;
    if (!readTrack(reader, p1Count, p1) || !readTrack(reader, p2Count, p2)) return false;
    if (reader.position() - start != chunkSize) return false;

    AttemptData data;
    data.p1 = std::move(p1);
    data.p2 = std::move(p2);
    return attempts.emplace(static_cast<int32_t>(serial), std::move(data)).second;
}

bool readPath(
    Reader& reader,
    uint32_t chunkSize,
    Session& selected
) {
    const size_t start = reader.position();
    uint32_t version = 0;
    uint32_t sessionCount = 0;
    int32_t activeSessionId = 0;
    int32_t selectedSessionId = 0;
    uint8_t frozen = 0;
    uint8_t padding[3]{};

    if (!reader.read(version) || !reader.read(sessionCount) ||
        !reader.read(activeSessionId) || !reader.read(selectedSessionId) ||
        !reader.read(frozen)) return false;
    for (auto& value : padding) {
        if (!reader.read(value)) return false;
    }

    if (version != kPathVersionV5 || sessionCount > kMaxSessions) return false;

    bool foundSelected = false;
    bool foundActive = false;
    Session active;
    Session chosen;

    for (uint32_t i = 0; i < sessionCount; ++i) {
        int32_t sessionId = 0;
        uint32_t serialCount = 0;
        uint32_t segmentCount = 0;
        float startX = 0.0f;
        float startY = 0.0f;
        float endX = 0.0f;
        uint8_t completed = 0;
        uint8_t sessionFrozen = 0;
        uint8_t sessionPadding[2]{};

        if (!reader.read(sessionId) || !reader.read(serialCount) ||
            !reader.read(segmentCount) || !reader.read(startX) ||
            !reader.read(startY) || !reader.read(endX) ||
            !reader.read(completed) || !reader.read(sessionFrozen) ||
            !reader.read(sessionPadding[0]) || !reader.read(sessionPadding[1]) ||
            serialCount > kMaxSessionItems || segmentCount > kMaxSessionItems) return false;

        const uint64_t bytesNeeded = uint64_t(serialCount) * 4u + uint64_t(segmentCount) * 48u;
        if (bytesNeeded > reader.remaining()) return false;

        for (uint32_t n = 0; n < serialCount; ++n) {
            int32_t serial = 0;
            if (!reader.read(serial)) return false;
        }

        Session session;
        session.id = sessionId;
        session.segments.reserve(segmentCount);
        for (uint32_t n = 0; n < segmentCount; ++n) {
            Segment segment;
            float startSegmentX = 0.0f;
            float endSegmentX = 0.0f;
            float maxXReached = 0.0f;
            if (!reader.read(startSegmentX) || !reader.read(endSegmentX) ||
                !reader.read(segment.ownerSerial) || !reader.read(segment.p1Frames) ||
                !reader.read(segment.p2Frames) || !reader.read(maxXReached) ||
                !reader.read(segment.baseTimeOffset) ||
                !reader.read(segment.localStartTime) ||
                !reader.read(segment.localEndTime)) return false;

            if (!std::isfinite(startSegmentX) || !std::isfinite(endSegmentX) ||
                !std::isfinite(maxXReached) || !std::isfinite(segment.baseTimeOffset) ||
                !std::isfinite(segment.localStartTime) || !std::isfinite(segment.localEndTime) ||
                segment.ownerSerial < 0 || segment.p1Frames < 0 || segment.p2Frames < 0 ||
                segment.localEndTime < segment.localStartTime) return false;
            session.segments.push_back(segment);
        }

        if (sessionId == selectedSessionId) {
            chosen = std::move(session);
            foundSelected = true;
        }
        if (sessionId == activeSessionId) {
            active = std::move(session);
            foundActive = true;
        }
    }

    if (reader.position() - start != chunkSize) return false;
    if (foundSelected) selected = std::move(chosen);
    else if (foundActive) selected = std::move(active);
    else return false;
    return !selected.segments.empty();
}

}

ApxImportResult importApxPracticePath(const std::filesystem::path& path) {
    ApxImportResult result;
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        result.error = "Impossible d'ouvrir le fichier APX.";
        return result;
    }

    std::vector<uint8_t> bytes(
        (std::istreambuf_iterator<char>(file)),
        std::istreambuf_iterator<char>{}
    );
    if (bytes.size() < 8) {
        result.error = "Le fichier APX est incomplet.";
        return result;
    }

    Reader reader(bytes);
    char magic[4]{};
    uint32_t version = 0;
    if (!reader.read(magic[0]) || !reader.read(magic[1]) ||
        !reader.read(magic[2]) || !reader.read(magic[3]) ||
        !reader.read(version) || std::memcmp(magic, "APX2", 4) != 0 ||
        version != kApxVersion) {
        result.error = "Format non pris en charge : Holdify attend un fichier APX2 v8.";
        return result;
    }

    std::unordered_map<int32_t, AttemptData> attempts;
    Session selectedSession;
    bool foundPath = false;

    while (reader.remaining() != 0) {
        uint32_t chunkType = 0;
        uint32_t chunkSize = 0;
        if (!reader.read(chunkType) || !reader.read(chunkSize) ||
            chunkSize > kMaxChunkSize || chunkSize > reader.remaining()) {
            result.error = "Le fichier APX contient un bloc invalide ou tronqué.";
            return result;
        }

        if (chunkType == kChunkAtt3) {
            if (!readAttempt(reader, chunkSize, attempts)) {
                result.error = "Une tentative APX est invalide ou utilise un mode dual non pris en charge.";
                return result;
            }
        } else if (chunkType == kChunkPath) {
            if (foundPath || !readPath(reader, chunkSize, selectedSession)) {
                result.error = "Le parcours de pratique APX est invalide ou non pris en charge.";
                return result;
            }
            foundPath = true;
        } else {
            result.error = "Le fichier contient un type de bloc APX non pris en charge.";
            return result;
        }
    }

    if (!foundPath) {
        result.error = "Aucun parcours de pratique n'a été trouvé dans ce fichier APX.";
        return result;
    }

    std::sort(
        selectedSession.segments.begin(),
        selectedSession.segments.end(),
        [](const Segment& left, const Segment& right) {
            return left.baseTimeOffset + left.localStartTime <
                right.baseTimeOffset + right.localStartTime;
        }
    );

    struct TimedTransition {
        double time = 0.0;
        conversion::InputTransition transition;
    };

    std::vector<TimedTransition> timedTransitions;
    bool previousHoldP1 = false;
    bool previousHoldP2 = false;
    double lastX1 = 0.0;
    double lastY1 = 0.0;
    double lastTime1 = 0.0;
    double lastX2 = 0.0;
    double lastY2 = 0.0;
    double lastTime2 = 0.0;
    size_t totalFrames = 0;

    for (const auto& segment : selectedSession.segments) {
        const auto attempt = attempts.find(segment.ownerSerial);
        if (attempt == attempts.end()) {
            result.error = "Une tentative référencée par le parcours est absente du fichier APX.";
            return result;
        }

        const auto& data = attempt->second;
        if (static_cast<size_t>(segment.p1Frames) != data.p1.size() ||
            static_cast<size_t>(segment.p2Frames) != data.p2.size()) {
            result.error = "Le nombre total de frames d'une tentative APX ne correspond pas aux données enregistrées.";
            return result;
        }

        const double segmentStartTime = segment.baseTimeOffset + segment.localStartTime;
        const double segmentEndTime = segment.baseTimeOffset + segment.localEndTime;
        constexpr double frameTimeTolerance = 1.0 / 48000.0;
        bool segmentHasFrames = false;
        const auto collectTrack = [&](const std::vector<Frame>& frames, bool player2) -> bool {
            auto first = std::lower_bound(
                frames.begin(), frames.end(), segmentStartTime,
                [](const Frame& frame, double time) { return frame.time < time - frameTimeTolerance; }
            );
            auto last = std::upper_bound(
                first, frames.end(), segmentEndTime,
                [](double time, const Frame& frame) { return time + frameTimeTolerance < frame.time; }
            );

            const size_t selectedCount = static_cast<size_t>(std::distance(first, last));
            totalFrames += selectedCount;
            if (totalFrames > 10'000'000u) return false;

            if (selectedCount != 0) {
                segmentHasFrames = true;
            }

            bool& previousHold = player2 ? previousHoldP2 : previousHoldP1;
            double& lastX = player2 ? lastX2 : lastX1;
            double& lastY = player2 ? lastY2 : lastY1;
            double& lastTime = player2 ? lastTime2 : lastTime1;
            for (auto frame = first; frame != last; ++frame) {
                lastX = frame->x;
                lastY = frame->y;
                lastTime = frame->time;
                if (frame->hold != previousHold) {
                    timedTransitions.push_back({
                        frame->time,
                        {frame->x, frame->y, frame->hold, player2, frame->time}
                    });
                    previousHold = frame->hold;
                }
            }
            return true;
        };

        if (!collectTrack(data.p1, false) || !collectTrack(data.p2, true)) {
            result.error = "Le parcours APX dépasse la limite de frames autorisée.";
            return result;
        }
        if (!segmentHasFrames) {
            result.error = "Aucune frame ne correspond à la plage temporelle d'un segment APX.";
            return result;
        }
    }

    std::stable_sort(
        timedTransitions.begin(),
        timedTransitions.end(),
        [](const TimedTransition& left, const TimedTransition& right) {
            return left.time < right.time;
        }
    );
    result.transitions.reserve(timedTransitions.size() + 2);
    for (const auto& timed : timedTransitions) result.transitions.push_back(timed.transition);

    if (previousHoldP1) result.transitions.push_back({lastX1, lastY1, false, false, lastTime1});
    if (previousHoldP2) result.transitions.push_back({lastX2, lastY2, false, true, lastTime2});

    if (result.transitions.empty()) {
        result.error = "Aucun changement d'état de clic n'a été trouvé dans le parcours APX.";
        return result;
    }

    result.ok = true;
    return result;
}

}
