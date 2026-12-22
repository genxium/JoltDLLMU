using Google.Protobuf;
using JoltCSharp;
using System;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.AddressableAssets;

public class SFXSourceAnimController : AbstractCacheableAnimNode<IMessage, Enum, IMessage, string> {

    private float realtimeAttenuation = 0f;
    public void SetRealtimeAttenuation(in float val) {
        realtimeAttenuation = val;
    }

    public SFXSourceAnimController() {
        SetUd(0);
        SetCacheGroupId("");
    }

    protected new Animator getMainAnimator() {
        return null;
    }

    /// <summary>
    /// Per-clip loudness rebalance, multiplied on top of "PlayerSettingsManager.GetSfxVolume()".
    /// <para>
    /// IMPORTANT: "AudioSource.volume" is clamped to [0, 1] by Unity, so this table can only ever ATTENUATE.
    /// </para>
    /// <para>
    /// HISTORY (2026-12-01): this table used to be anchored to "PistolEmit" at 1.0, on the belief that its -26.6 dBFS
    /// RMS was the quietest legitimate clip and everything loud had to come down to meet it. It was not. "PistolEmit.ogg"
    /// was a copy of "ChargedPistolEmit.ogg" stored 12 dB low -- whole-file correlation 0.99981, fitted gain +11.99 dB,
    /// residual -34 dB -- so the table was normalising the entire SFX bed down to an asset-level gain error. Worse,
    /// "Piercing" (the bullet impact, used by 20 of 42 bullets) was never in the table at all: it played at 1.0 and was
    /// the loudest thing in the mix, 9.6 dB ABOVE the shot. That inversion, not the timbre, is what read as "quiet, no Pang".
    /// </para>
    /// <para>
    /// FIX APPLIED: "PistolEmit.ogg" was re-normalised in place from -26.6 to -18.1 dBFS RMS (peak -3.8 dBFS, waveform
    /// otherwise identical, +8.62 dB, 44.1 kHz stereo as before; original parked at "Captures/PistolEmit.ogg.bak"), and the
    /// pistol family below is re-anchored to it. Effective one-shot level (clip RMS + 20log10(gain)) is now:
    /// shot -18.1, charged shot -18.5, impact -22.1 -- the shot leads, the impact follows underneath, which is the
    /// relationship the Metal Slug reference recording shows.
    /// </para>
    /// <para>
    /// Targets follow "AESTHETIC_REVIEW_BOSS_BATTLE.md": one-shots around -18 dBFS RMS with a -1 dBFS peak ceiling. Only the
    /// pistol family has been re-levelled so far; the entries still at their old values ("SlashHit1", "Melee_Hit1",
    /// "Explosion1", "Whoosh*") remain 4-9 dB under that target and await the full one-shot pass. Clips absent from the
    /// table play unchanged at 1.0.
    /// </para>
    /// </summary>
    private static readonly Dictionary<string, float> CLIP_GAIN = new Dictionary<string, float> {
        { "PistolEmit", 1.00f },          // -18.1 dBFS RMS / -3.8 peak after the asset re-normalisation -- the anchor
        { "ChargedPistolEmit", 0.72f },   // -15.7 dBFS RMS -> -18.5 (was 0.32 only because of the 12 dB asset bug)
        { "Piercing", 0.62f },            // -18.0 dBFS RMS -> -22.1; the bullet impact sits ~4 dB under the shot
        // [REMINDER] FootStep1 keeps the level it had when "GetSfxVolume()" sat at 62 % (0.62 x 1.00). Raising the
        // SFX volume to unity must make the SHOTS reach full scale, not make everything louder -- a looping footstep
        // at 1.0 would be +4.15 dB over where it was tuned, and it never stops. 0.62 x 1.00 reproduces the old value
        // exactly, and still scales down proportionally if the player lowers the slider.
        { "FootStep1", 0.62f },           // looping walk sound -- deliberately NOT raised with the volume change
        { "SlashHit1", 0.56f },           // -19.5 dBFS RMS  (unchanged; still 5 dB under target)
        { "Melee_Hit1", 0.79f },          // -22.5 dBFS RMS  (unchanged)
        { "Explosion1", 0.36f },          // -13.7 dBFS RMS  (unchanged; still the loudest single clip when stacked)
        { "Whoosh1", 0.48f },             // -26.3 dBFS RMS  (unchanged; stays behind everything)
        { "Whoosh2", 0.48f },
        { "Whoosh3", 0.48f },
        // Pickup clips are authored to the same -18 dBFS RMS target; the pickup player calls this table directly.
        { "PickupCoin", 1.00f },
        { "PickupCrystal", 1.00f },
        { "PickupHp", 1.00f },
        { "PickupMp", 1.00f },
    };

    public static float ResolveClipGain(string clipName) {
        if (string.IsNullOrEmpty(clipName)) return 1.0f;
        float ret;
        return CLIP_GAIN.TryGetValue(clipName, out ret) ? ret : 1.0f;
    }

    protected override bool lazyInit() {
        if (null != audioClip && null != audioSource) {
            return true;
        }
        if (clipLoadFailed) {
            // The SFX asset is missing: stay silent and let "updateAnim" return false so "HideInactiveAnimNodes" retires this node.
            return false;
        }

        audioSource = GetComponent<AudioSource>();
        if (null == audioSource) {
            audioSource = gameObject.AddComponent<AudioSource>();
        }
        var clipName = GetCacheGroupId();
        var fullAddress = $"SFX/{clipName}";
        AudioClip loadedClip = null;
        try {
            /*
            [REMINDER] Probe with "LoadResourceLocationsAsync" FIRST: for an unknown key it returns an EMPTY list,
            while "LoadAssetAsync" LOGS an "InvalidKeyException" from inside the ResourceManager -- that log happens
            outside any try/catch at this call site, which is why the exception "persisted" in the console even
            after the load was wrapped. Only touch "LoadAssetAsync" once a location is known to exist.
            */
            var locations = Addressables.LoadResourceLocationsAsync(fullAddress).WaitForCompletion();
            if (null != locations && 0 < locations.Count) {
                var handle = Addressables.LoadAssetAsync<AudioClip>(fullAddress);
                loadedClip = handle.WaitForCompletion();
            } else {
                Debug.LogWarning($"[SFXSourceAnimController] no SFX asset found at \"{fullAddress}\"; this clip stays silent until it is imported.");
            }
        } catch (System.Exception loadEx) {
            /*
            [WARNING] A missing SFX asset must NEVER break rendering. Uncaught, this exception aborts the whole
            per-rdf update in "AbstractJoltMapController.applyRdf" right at the SFX call -- everything after it
            (damage VFX, camera shake, interpolation, ...) stops updating for the rest of that frame, which is
            exactly what made the death ANIMATION look broken when "SFX/Death1" was configured but not yet imported.
            */
            Debug.LogWarning($"[SFXSourceAnimController] failed to load \"{fullAddress}\": {loadEx.Message}; this clip stays silent.");
        }
        if (null == loadedClip) {
            clipLoadFailed = true;
            return false;
        }
        audioClip = loadedClip;
        audioSource.clip = audioClip;

        // [REMINDER] Resolve the rebalance gain BEFORE the first volume assignment, so a pooled source never plays one
        // frame at full scale before its attenuation lands.
        clipGain = ResolveClipGain(clipName);
        audioSource.volume = PlayerSettingsManager.Instance.GetSfxVolume() * clipGain;

        // [REMINDER] Pitch is pinned to 1.0 for every clip. The +-6 % per-shot jitter that used to live in
        // "updateAnimUnderlying" was removed at the owner's request: a shift of up to a semitone makes the same
        // sample sound different on every shot, which is audible as "this does not sound like the file". Setting it
        // here rather than per shot matters because pooled AudioSources are REUSED -- a source left at 1.05 by an
        // older build would stay detuned forever otherwise.
        audioSource.pitch = 1.0f;

        loopingSfxNames.Add("FootStep1");

        return true;
    }

    protected override bool updateAnimUnderlying(in int currRdfId, in IMessage ins, in Enum newTargetState, in IMessage insConfig, in int frameIdxInAnim) {
        if (null == audioClip) {
            // Failed (or still loading) clip: leave the node un-updated so it gets retired instead of touching "audioClip.name" below.
            return false;
        }
        // [REMINDER] Volume is "SfxVolume x clipGain" only. The old manual distance term, "x (1 - realtimeAttenuation)",
        // is gone because the source is now a real 3D source ("spatialBlend = 1"): Unity attenuates it from the
        // listener with a logarithmic rolloff, minDistance 16 (the same 16 units the old "SFX_ATTENUATION_REFERENCE_
        // DISTANCE" used). Applying both would attenuate twice. "SetRealtimeAttenuation" is kept but unused.
        audioSource.volume = PlayerSettingsManager.Instance.GetSfxVolume() * clipGain;
        traceBulletId = (ins is jtshared.Bullet traceBulletIns) ? traceBulletIns.Id : 0u;
        if (currRdfId <= GetLastActiveRdfId()) {
            // Could be induced by rollback-chasing
            return false;
        }
        if (loopingSfxNames.Contains(audioClip.name)) {
            if (!audioSource.isPlaying) {
                audioSource.Play();
            }
        } else {
            float estimatedSecondsPerRdf = PbPrimitivesOverride.Instance.getUnderlying().EstimatedSecondsPerRdf;

            // [REMINDER] "frameIdxInAnim" is "bullet.FramesInBlState", which RESETS to 0 when the bullet goes
            // StartUp -> Active. For a non-melee bullet the emit clip spans BOTH states as one playback period
            // (see "SFXSourceAnimPool.CalcSfxName"), so the Active stretch has to be offset by the StartUp duration.
            int absoluteFrameIdx = frameIdxInAnim;
            if (ins is jtshared.Bullet bulletIns
                && insConfig is jtshared.BulletConfig bulletConfigIns
                && jtshared.BulletType.Melee != bulletConfigIns.BType
                // [Summon] NOT offset by "StartupFrames": a carrier's StartUp plays nothing at all (see
                // "SFXSourceAnimPool.CalcSfxName"), so its emit clip starts fresh on the ACTIVE frame where the NPC
                // pops in -- otherwise a "StartupFrames" of 30/52 would start the clip half-way through / after it.
                && jtshared.BulletType.Summon != bulletConfigIns.BType
                && jtshared.BulletState.Active == bulletIns.BlState) {
                absoluteFrameIdx += bulletConfigIns.StartupFrames;
            }

            // [REMINDER] ANCHOR the clip to the first RDF this node is used for THIS entity, instead of trusting
            // "frameIdxInAnim" to be 0 on that frame. It is not: a bullet can first become eligible for SFX a few
            // RDFs after it spawned (camera-bounds test in "applyRdf"), so "frameIdxInAnim" was already 1-3, and
            // the clip started 17-50 ms in -- past its attack. For a percussive sound that is exactly the difference
            // between a punch and a click, and it is inaudible in every measurement of the asset itself. Anchoring
            // makes the first update of each entity start at sample 0 while still advancing with the sim frames
            // afterwards, so rollback correction keeps working.
            if (sfxAnchorUd != GetUd()) {
                sfxAnchorUd = GetUd();
                sfxAnchorAbsoluteFrameIdx = absoluteFrameIdx;
                sfxPlaybackStarted = false;
            }
            int elapsedFrameIdx = Mathf.Max(0, absoluteFrameIdx - sfxAnchorAbsoluteFrameIdx);
            float expectedTime = elapsedFrameIdx * estimatedSecondsPerRdf;

            if (!sfxPlaybackStarted) {
                // First time this entity is seen: start at sample 0 (the anchor makes "expectedTime" 0 here).
                if (expectedTime < audioClip.length - 1e-3f) {
                    audioSource.time = Mathf.Max(0f, expectedTime);
                    audioSource.Play();
                    sfxPlaybackStarted = true;
                    EmitLog("START", $" state={newTargetState} t={expectedTime:F3}");
                }
            } else if (audioSource.isPlaying) {
                // [TOLERANCE-BASED RESYNC] The free-running audio clock is allowed to drift away from the
                // sim-derived expectation. Only a drift too large to be ordinary frame-rate mismatch is a
                // real discontinuity (rollback / hitch), and only then do we snap the playhead. A seek is
                // what makes the sound "unlike the file", so it must never happen during steady playback.
                float driftSeconds = Mathf.Abs(audioSource.time - expectedTime);
                if (expectedTime >= audioClip.length - 1e-3f) {
                    // The sim says this one-shot should be over.
                    audioSource.Stop();
                    EmitLog("END", $" expected-end at={audioSource.time:F3}/{audioClip.length:F3}");
                } else if (driftSeconds > GetResyncToleranceSeconds(audioClip, estimatedSecondsPerRdf)) {
                    float fromT = audioSource.time;
                    audioSource.time = expectedTime;
                    EmitLog("SEEK", $" resync from={fromT:F3} to={expectedTime:F3} drift={driftSeconds:F3}");
                }
                // else: close enough -- leave it alone and let it play out.
            }
        }

        return true;
    }

    /////////////////////////////////////////////////////////////////////////////////////////
    protected override void Start() {
        base.Start();
    }

    protected AudioClip audioClip;
    protected AudioSource audioSource;
    private bool clipLoadFailed = false;

    /// <summary>Rebalance multiplier for the currently loaded clip; see "CLIP_GAIN". Always in (0, 1].</summary>
    protected float clipGain = 1.0f;

    /// <summary>
    /// Tolerance between the free-running audio clock and the sim-derived expected position. A seek is issued
    /// only when the drift exceeds this, so it must be larger than ordinary frame-rate mismatch (~17 % here)
    /// yet smaller than a real rollback jump. A positive serialized value overrides the formula below, so the
    /// tolerance can be tuned live in the Inspector while testing.
    /// </summary>
    [SerializeField] private float resyncToleranceSeconds = -1f;

    private float GetResyncToleranceSeconds(AudioClip clip, float estimatedSecondsPerRdf) {
        if (resyncToleranceSeconds > 0f) return resyncToleranceSeconds;
        return Mathf.Max(4f * estimatedSecondsPerRdf, 0.30f * clip.length);
    }

    /// <summary>
    /// Entity this node is currently anchored to, and the absolute frame index at which that entity's sound first
    /// reached this node. The clip starts at sample 0 for it, then advances with the simulation frames -- see the
    /// "ANCHOR" reminder in "updateAnimUnderlying" for why the raw frame index cannot be trusted on first sight.
    /// </summary>
    private ulong sfxAnchorUd = ulong.MaxValue;
    private int sfxAnchorAbsoluteFrameIdx = 0;

    /// <summary>
    /// True once this node has started a non-looping clip for its current entity. A one-shot that has
    /// already begun must NOT be restarted just because the lagging frame clock (which advances slower
    /// than wall time) still reads below the clip length after the clip has naturally ended. That
    /// re-trigger is the second "START" seen in the trace, and it is what chops the audible ending.
    /// Reset when the node is re-anchored to a different entity.
    /// </summary>
    private bool sfxPlaybackStarted = false;

    protected HashSet<string> loopingSfxNames = new HashSet<string>();

    /////////////////////////////////////////////////////////////////////////////////////////
    // [INSTRUMENTATION] Per-bullet emit trace (low-frequency logs, not per-RDF). Follow one
    // bullet's pistol emit through the console. The two "it stopped early" signatures are:
    //   CUT        -- the node was retired while the clip was still playing (bullet left the
    //                 camera-bounds test or left the frame entirely) -> audioSource.Stop().
    //   TRANSITION -- the bullet's SFX name changed (emit -> hit), which parks the emit node
    //                 "infinitely far" and lets 3D rolloff silence it BEFORE the clip finished.
    public static bool EmitTraceEnabled = false;
    public static string EmitTraceFilter = "PistolEmit1"; // "" traces every SFX clip

    private uint traceBulletId = 0;

    private void EmitLog(in string evt, in string extra) {
        if (!EmitTraceEnabled) return;
        string clip = GetCacheGroupId();
        if (!string.IsNullOrEmpty(EmitTraceFilter)
            && !string.Equals(clip, EmitTraceFilter, StringComparison.OrdinalIgnoreCase)) return;
        Debug.Log($"[SFXEMIT] {evt} bulletId={traceBulletId} ud={GetUd()} clip={clip}{extra}");
    }

    private static readonly Dictionary<ulong, string> s_lastSfxNameByUd = new Dictionary<ulong, string>();

    public static void TraceSfxTransition(in ulong ud, in uint bulletId, in string newSfxName, in jtshared.BulletState state) {
        if (!EmitTraceEnabled) return;
        string old;
        s_lastSfxNameByUd.TryGetValue(ud, out old);
        if (old != newSfxName) {
            bool traceAll = string.IsNullOrEmpty(EmitTraceFilter);
            bool oldMatch = !traceAll && string.Equals(old, EmitTraceFilter, StringComparison.OrdinalIgnoreCase);
            bool newMatch = !traceAll && string.Equals(newSfxName, EmitTraceFilter, StringComparison.OrdinalIgnoreCase);
            if (traceAll || oldMatch || newMatch) {
                Debug.Log($"[SFXEMIT] TRANSITION bulletId={bulletId} ud={ud} state={state} sfx '{old}' -> '{newSfxName}'");
            }
        }
        s_lastSfxNameByUd[ud] = newSfxName;
    }

    public new void hideSelfCleanUp() {
        if (null != audioSource) {
            if (audioSource.isPlaying) {
                EmitLog("CUT", $" retired while playing at={audioSource.time:F3}/{audioClip.length:F3}");
            }
            audioSource.Stop();
        }
        /*
        [REMINDER] Reset the one-shot anchor on retirement. A cached node reactivated later for the SAME entity kept
        "sfxPlaybackStarted == true" with a stale anchor, so a one-shot clip silently never played again -- e.g. a
        respawned player dying a second time, or a second jump after landing. Looping clips are unaffected: their
        branch restarts via "isPlaying" alone.
        */
        sfxPlaybackStarted = false;
        sfxAnchorUd = ulong.MaxValue;
    }
}
