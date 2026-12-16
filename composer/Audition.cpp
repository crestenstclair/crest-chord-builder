#include "Audition.h"

namespace crest {
uint32_t Audition::post(Sequence clip) {
    const juce::SpinLock::ScopedLockType lock(mailbox);
    clip.id = ++serial;
    std::swap(queued, clip);
    pending = true;
    return serial;
}
uint32_t Audition::submit(const composer::PerformanceRender &clip, bool sample) {
    const double secondsPerTick = 60.0 / (clip.bpm * composer::performancePPQ);
    Sequence sequence;
    sequence.channel = clip.drums ? 10 : 1;
    // A quick listen starts on the first attack. Retain absolute times and
    // earlier slot boundaries so the full roll still highlights the right chord.
    if (sample && !clip.notes.empty()) sequence.start = clip.notes.front().startTick * secondsPerTick;
    double end = clip.totalTicks * secondsPerTick;
    if (sample) end = std::min(end, sequence.start + 3.);
    for (int tick : clip.slotStarts)
        if (tick * secondsPerTick < end) sequence.boundaries.push_back(tick * secondsPerTick);
    sequence.boundaries.push_back(end);
    auto &events = sequence.notes;
    events.reserve(2 * clip.notes.size());
    for (const auto &note : clip.notes) {
        if (secondsPerTick * note.startTick >= end) break;
        events.push_back({secondsPerTick * note.startTick, note.pitch, note.velocity});
        events.push_back({std::min(end, secondsPerTick * note.endTick), note.pitch, 0});
    }
    std::sort(events.begin(), events.end(), [](const auto &a, const auto &b) {
        return std::tie(a.seconds, a.velocity) < std::tie(b.seconds, b.velocity);
    });
    return post(std::move(sequence));
}
void Audition::stop() {
    post({});
    published.store(Cursor{}, std::memory_order_relaxed); // also clear when the host suspends DSP
}
void Audition::prepare(double sampleRate) {
    rate = std::max(1., sampleRate);
    for (auto &l : lit)
        l = false;
    playing = {};
    published.store(Cursor{}, std::memory_order_relaxed);
    next = nextBoundary = 0;
    elapsed = 0;
    stop();
}
void Audition::silence(juce::MidiBuffer &midi) {
    for (int i = 0; i < 128; ++i) {
        if (lit[i].exchange(false, std::memory_order_relaxed))
            midi.addEvent(juce::MidiMessage::noteOff(soundingChannel, i), 0);
    }
}
void Audition::trigger(const Event &e, int offset, juce::MidiBuffer &midi) {
    const bool noteOn = e.velocity != 0;
    lit[e.pitch] = noteOn;
    midi.addEvent(noteOn ? juce::MidiMessage::noteOn(soundingChannel, e.pitch, static_cast<juce::uint8>(e.velocity))
                             : juce::MidiMessage::noteOff(soundingChannel, e.pitch),
                  offset);
}
void Audition::process(int numSamples, juce::MidiBuffer &midi) {
    midi.clear();
    if (numSamples == 0)
        return;
    bool replaced = false;
    {
        const juce::SpinLock::ScopedTryLockType lock(mailbox);
        if (lock.isLocked() && pending) {
            std::swap(playing, queued);
            pending = false;
            replaced = true;
        }
    }
    if (replaced) {
        silence(midi);
        soundingChannel = playing.channel;
        elapsed = std::llround(playing.start * rate);
        next = nextBoundary = 0;
        published.store(Cursor{}, std::memory_order_relaxed);
    }
    while (next < playing.notes.size()) {
        const auto offset = std::llround(playing.notes[next].seconds * rate) - elapsed;
        if (offset >= numSamples)
            break;
        int sample = int(std::max<int64_t>(0, offset));
        trigger(playing.notes[next++], sample, midi);
    }
    elapsed += numSamples;
    if (nextBoundary < playing.boundaries.size())
        position.store(float(elapsed / rate), std::memory_order_relaxed);
    while (nextBoundary < playing.boundaries.size() && std::llround(playing.boundaries[nextBoundary] * rate) < elapsed) {
        const int index = int(nextBoundary++);
        published.store(nextBoundary == playing.boundaries.size() ? Cursor{} : Cursor{playing.id, index},
                        std::memory_order_relaxed);
    }
}
} // namespace crest
