#include "DSP/StepSequencer.h"
#include <algorithm>

namespace vs
{

void StepSequencer::prepare (double newSampleRate)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
    heldKeys.reserve (16);
    recalculateStepLength();
    reset();
}

void StepSequencer::reset() noexcept
{
    running = false;
    noteActive = false;
    samplesUntilStep = 0.0;
    gateSamplesRemaining = 0.0;
    currentIndex = 0;
    pendingIndex = 0;
    pendulumDirection = 1;
    currentCurve = 0.0f;
    currentVelocity = 0.0f;
    heldKeys.clear();
    wasTransportPlaying = false;
}

void StepSequencer::recalculateStepLength() noexcept
{
    const double bpm = juce::jlimit (20.0, 400.0, tempoBpm);
    samplesPerStep = juce::jmax (16.0, beatsPerStep * (60.0 / bpm) * sampleRate);
}

void StepSequencer::setMode (SeqMode newMode) noexcept
{
    if (newMode == mode)
        return;

    mode = newMode;

    // Changing mode re-arms the pattern. `noteActive` is deliberately left
    // alone so that process() still emits the note-off for whatever was
    // sounding — clearing it here would hang the note.
    running = false;
    startFromBeginning();
}

void StepSequencer::setLength (int numSteps) noexcept
{
    length = juce::jlimit (1, kNumSeqSteps, numSteps);
    if (currentIndex >= length)
        currentIndex = 0;
}

void StepSequencer::setBeatsPerStep (double beats) noexcept
{
    if (! juce::approximatelyEqual (beats, beatsPerStep))
    {
        beatsPerStep = juce::jmax (1.0 / 64.0, beats);
        recalculateStepLength();
    }
}

void StepSequencer::setTempo (double bpm) noexcept
{
    if (! juce::approximatelyEqual (bpm, tempoBpm))
    {
        tempoBpm = bpm;
        recalculateStepLength();
    }
}

void StepSequencer::setStep (int index, const Step& step) noexcept
{
    jassert (juce::isPositiveAndBelow (index, kNumSeqSteps));
    steps[(size_t) index] = step;
}

void StepSequencer::setTransport (bool playing, double ppqPosition) noexcept
{
    transportPlaying = playing;
    transportPpq = ppqPosition;
}

void StepSequencer::startFromBeginning() noexcept
{
    currentIndex = 0;
    pendingIndex = 0;
    pendulumDirection = 1;
    samplesUntilStep = 0.0;
}

void StepSequencer::advanceIndex() noexcept
{
    if (length <= 1)
    {
        currentIndex = 0;
        return;
    }

    switch (direction)
    {
        case SeqDirection::forward:
            currentIndex = (currentIndex + 1) % length;
            break;

        case SeqDirection::reverse:
            currentIndex = (currentIndex + length - 1) % length;
            break;

        case SeqDirection::pendulum:
            currentIndex += pendulumDirection;
            if (currentIndex >= length - 1)
            {
                currentIndex = length - 1;
                pendulumDirection = -1;
            }
            else if (currentIndex <= 0)
            {
                currentIndex = 0;
                pendulumDirection = 1;
            }
            break;

        case SeqDirection::random:
            currentIndex = juce::jlimit (0, length - 1,
                                         (int) (rng.nextUnipolar() * (float) length));
            break;

        case SeqDirection::numDirections:
        default:
            break;
    }
}

void StepSequencer::releaseActiveNote (int sampleOffset, juce::Array<Event>& events)
{
    if (! noteActive)
        return;

    Event e;
    e.type = Event::Type::noteOff;
    e.sampleOffset = sampleOffset;
    e.note = activeNote;
    e.stepIndex = currentIndex;
    e.curve = currentCurve;
    e.stepVelocity = currentVelocity;
    events.add (e);

    noteActive = false;
    gateSamplesRemaining = 0.0;
}

void StepSequencer::triggerStep (int sampleOffset, juce::Array<Event>& events)
{
    if (pendingIndex >= 0)
    {
        currentIndex = juce::jlimit (0, length - 1, pendingIndex);
        pendingIndex = -1;
    }
    else
    {
        advanceIndex();
    }

    const auto& step = steps[(size_t) currentIndex];

    currentCurve = step.curve;
    currentVelocity = step.velocity;

    // The lanes advance even on muted steps, and the event carries their values
    // so they land on the right sample rather than on a render-block boundary.
    {
        Event lanes;
        lanes.type = Event::Type::stepAdvance;
        lanes.sampleOffset = sampleOffset;
        lanes.stepIndex = currentIndex;
        lanes.curve = currentCurve;
        lanes.stepVelocity = currentVelocity;
        events.add (lanes);
    }

    if (! step.enabled)
        return;

    // A tie (gate > 1) keeps the previous note alive until the new one starts.
    releaseActiveNote (sampleOffset, events);

    const int base = mode == SeqMode::run ? rootNote : transposeNote;
    const int note = juce::jlimit (0, 127, base + step.note + octaveShift * 12);

    Event e;
    e.type = Event::Type::noteOn;
    e.sampleOffset = sampleOffset;
    e.note = note;
    e.velocity = juce::jlimit (0.0f, 1.0f, step.velocity
                                             * (mode == SeqMode::run ? 1.0f : keyVelocity * 1.25f));
    e.stepIndex = currentIndex;
    e.curve = currentCurve;
    e.stepVelocity = currentVelocity;
    events.add (e);

    noteActive = true;
    activeNote = note;
    gateSamplesRemaining = samplesPerStep * (double) juce::jlimit (0.05f, 2.0f, step.gate * gateScale);
}

bool StepSequencer::keyPressed (int midiNote, float velocity, juce::Array<Event>& events)
{
    if (! consumesKeyboard())
        return false;

    if (std::find (heldKeys.begin(), heldKeys.end(), midiNote) == heldKeys.end())
        heldKeys.push_back (midiNote);

    transposeNote = midiNote;
    keyVelocity = velocity;

    if (mode == SeqMode::keyTrigger)
    {
        // Retrigger from the top on the first key of a phrase, otherwise just
        // transpose what is already running.
        if (! running)
        {
            startFromBeginning();
            running = true;
        }
    }
    else // SeqMode::step
    {
        running = true;
        triggerStep (0, events);
    }

    return true;
}

void StepSequencer::keyReleased (int midiNote, juce::Array<Event>& events)
{
    if (! consumesKeyboard())
        return;

    heldKeys.erase (std::remove (heldKeys.begin(), heldKeys.end(), midiNote), heldKeys.end());

    if (! heldKeys.empty())
    {
        transposeNote = heldKeys.back();
        return;
    }

    running = false;
    releaseActiveNote (0, events);
}

void StepSequencer::process (int numSamples, juce::Array<Event>& events)
{
    if (mode == SeqMode::off)
    {
        if (noteActive)
            releaseActiveNote (0, events);

        running = false;
        wasTransportPlaying = transportPlaying;
        return;
    }

    if (mode == SeqMode::step)
    {
        // Driven entirely by note-ons; only the gate still needs a clock.
        if (noteActive)
        {
            gateSamplesRemaining -= (double) numSamples;
            if (gateSamplesRemaining <= 0.0)
                releaseActiveNote (juce::jmax (0, numSamples - 1), events);
        }

        wasTransportPlaying = transportPlaying;
        return;
    }

    if (mode == SeqMode::run)
    {
        // Lock to the transport when it starts rolling, then free-run on a
        // double accumulator so there is no integer rounding drift.
        if (transportPlaying && ! wasTransportPlaying)
        {
            const double stepPosition = transportPpq / beatsPerStep;
            const double floorPos = std::floor (stepPosition);
            const double fraction = stepPosition - floorPos;

            samplesUntilStep = fraction < 1.0e-9 ? 0.0 : (1.0 - fraction) * samplesPerStep;

            const long long absoluteStep = (long long) (fraction < 1.0e-9 ? floorPos : floorPos + 1.0);
            pendingIndex = (int) (((absoluteStep % length) + length) % length);
            pendulumDirection = 1;
            running = true;
        }
        else if (! running)
        {
            startFromBeginning();
            running = true;
        }
    }

    wasTransportPlaying = transportPlaying;

    if (! running)
    {
        // Key-trigger mode with no keys held, or a mode change mid-note.
        if (noteActive)
            releaseActiveNote (0, events);

        return;
    }

    for (int i = 0; i < numSamples; ++i)
    {
        if (noteActive)
        {
            gateSamplesRemaining -= 1.0;
            if (gateSamplesRemaining <= 0.0)
                releaseActiveNote (i, events);
        }

        samplesUntilStep -= 1.0;
        if (samplesUntilStep <= 0.0)
        {
            samplesUntilStep += samplesPerStep;
            triggerStep (i, events);
        }
    }
}

} // namespace vs
