using System;

/// <summary>
/// Maps a wish command encoded before a step to the first rendered RDF that consumes it, mirroring BaseBattle's
/// generating/delayed InputFrameDownsync window.
/// </summary>
public static class ReflectingPoolInputTiming {
    public static int ResolveAppliedRdfId(int preStepTimerRdfId, int inputDelayFrames, int inputScaleFrames) {
        if (preStepTimerRdfId < 0 || inputDelayFrames < 0 || inputScaleFrames < 0) return -1;
        // Native "UpsertSelfCmd" writes the command into the *generating* IFD "preStepTimerRdfId >> inputScaleFrames"
        // ("ConvertToGeneratingIfdId"), not into the delayed IFD consumed by the current step
        // ("(preStepTimerRdfId - inputDelayFrames) >> inputScaleFrames"). "Step" first consumes that generating IFD at
        // timer "(generatingIfdId << inputScaleFrames) + inputDelayFrames", producing the RDF one higher.
        int generatingIfdId = preStepTimerRdfId >> inputScaleFrames;
        // Timers before the first delayed IFD all clamp to IFD 0, so the first RDF already consumes it.
        if (generatingIfdId == 0) return preStepTimerRdfId + 1;
        int firstStepTimerRdfId = (generatingIfdId << inputScaleFrames) + inputDelayFrames;
        return Math.Max(preStepTimerRdfId, firstStepTimerRdfId) + 1;
    }
}

/// <summary>
/// Decides whether the close-ack latch must still suppress the wish card for an applied RDF. It must cover both the
/// queued-command interval and the delayed-input interval that follows encoding. The latch applies only to a
/// submitted choice/cancel: zero input never arms it and is a native no-op, leaving an open window's card intact.
/// </summary>
public static class ReflectingPoolCloseAckPolicy {
    public static bool MatchesWindow(int latchedTriggerId, int currentTriggerId) {
        return latchedTriggerId >= 0 && latchedTriggerId == currentTriggerId;
    }

    public static bool ShouldHold(bool windowStillOpen, bool commandPending, int targetRdfId, int appliedRdfId) {
        if (!windowStillOpen) return false;
        if (commandPending) return true;
        return targetRdfId >= 0 && appliedRdfId < targetRdfId;
    }

    public static bool ShouldRetry(bool windowStillOpen, bool commandPending, int targetRdfId, int appliedRdfId, int retriesLeft) {
        if (retriesLeft <= 0 || !windowStillOpen || commandPending) return false;
        return targetRdfId < 0 || appliedRdfId >= targetRdfId;
    }
}
