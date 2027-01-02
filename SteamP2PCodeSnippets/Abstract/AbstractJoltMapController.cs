using AOT;
using Assets.Scripts.MapParser;
using Google.Protobuf;
using Google.Protobuf.Collections;
using JoltCSharp;
using jtshared;
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using TMPro;
using UnityEngine;
using UnityEngine.AddressableAssets;
using static JoltCSharp.Bindings;
using static JoltCSharp.PbPrimitivesOverride;

public abstract class AbstractJoltMapController : MonoBehaviour {
    public static Quaternion cTurnbackAroundYAxis = new Quaternion(0, 1, 0, 0);

    public Material sprDefaultMaterial;

    public Material chMaterial;
    public Material blMaterial;

    public GameObject damageIndicatorPrefab;
    public GameObject inplaceHpBarPrefab;
    public GameObject aimingRayPrefab;
    public GameObject gameplayBtnsHintPrefab;
    public GameObject errStackLogPanelPrefab;
    public GameObject teamRibbonPrefab;

    public GameObject sfxSourcePrefab;
    public GameObject loadSfxSourcePrefab() {
        return sfxSourcePrefab;
    }

    protected GameObject errStackLogPanelObj;
    protected GameObject underlyingMap;
    public Canvas canvas;
    public Toast toast;

    protected uint selfJoinIndex = 0;
    public uint GetSelfJoinIndex() {
        return selfJoinIndex;
    }

    protected ulong selfUd = 0;
    public ulong GetSelfUd() {
        if (0 != selfUd) {
            return selfUd;
        }
        selfUd = APP_CalcPlayerUserData(selfJoinIndex);
        return selfUd;
    }

    protected int selfJoinIndexInt = 0;
    protected int selfJoinIndexArrIdx = -1;
    protected ulong selfJoinIndexMask = 0;
    protected string selfPlayerId = null;
    protected int selfCmdAuthKey = 0;
    protected int newChaserRdfId = 0;

    protected long battleState;
    protected bool battleResultIsSet;

    protected const float SFX_ATTENUATION_REFERENCE_DISTANCE = 16.0f; // Same magnitude as a typical character capsule radius
    protected const float SFX_ATTENUATION_REFERENCE_DISTANCE2 = SFX_ATTENUATION_REFERENCE_DISTANCE * SFX_ATTENUATION_REFERENCE_DISTANCE;

    protected float cameraCapMinX, cameraCapMaxX, cameraCapMinY, cameraCapMaxY; // The active bounds
    protected float grandCameraCapMinX, grandCameraCapMaxX, grandCameraCapMinY, grandCameraCapMaxY;

    protected float effInftyFar, npcInterpolationDis2Threshold;

    protected Dictionary<int, BattleResult> unconfirmedBattleResult;
    protected Dictionary<ulong, TriggerConfigFromTiled> triggerUdToConfigFromTiled;
    protected Dictionary<ulong, TrapConfigFromTiled> trapUdToConfigFromTiled;

    protected JoltCharacterAnimPool playerAnimPool = null;
    protected JoltCharacterAnimPool npcAnimPool = null;
    protected Dictionary<ulong, CharacterDownsync> activeChdDictionary = new Dictionary<ulong, CharacterDownsync>();
    protected JoltBulletAnimPool bulletAnimPool = null;
    protected JoltTrapAnimPool trapAnimPool = null;
    protected JoltTriggerAnimPool triggerAnimPool = null;
    protected Dictionary<ulong, Trigger> activeTriggerDictionary = new Dictionary<ulong, Trigger>();
    protected JoltInplaceHpBarAnimPool inplaceHpBarAnimPool = null;
    protected JoltAimingRayAnimPool aimingRayAnimPool = null;
    protected JoltPickableAnimPool pickableAnimPool = null;
    protected GameplayBtnsHintAnimPool gameplayBtnsHintAnimPool = null;
    protected SFXSourceAnimPool sfxSourceAnimPool = null;

    private sealed class ParalyzeVfxEntry {
        public GameObject gameObject;
        public LineRenderer[] arcs;
    }
    private readonly Dictionary<ulong, ParalyzeVfxEntry> paralyzeVfxByLookupKey = new Dictionary<ulong, ParalyzeVfxEntry>();
    private Material paralyzeVfxMaterial = null;
    private const int PARALYZE_VFX_ARC_COUNT = 3;
    private const int PARALYZE_VFX_POINT_COUNT = 6;
    private const float PARALYZE_VFX_HEIGHT_SCALE = 1f / 3f;
    private const float PARALYZE_VFX_WIDTH_SCALE = 2f / 3f;
    private const string THUNDERBOLT_STRIKER_ANIM_NAME = "ThunderBoltStriker";
    private const float THUNDERBOLT_STARTUP_ORB_HALF_HEIGHT = 18.5f / DEFAULT_PIXELS_PER_UNIT;
    private const float THUNDERBOLT_STARTUP_ORB_HEAD_GAP = 6f / DEFAULT_PIXELS_PER_UNIT;
    private readonly Dictionary<ulong, float> thunderBoltStartupAnchorYByOffenderUd = new Dictionary<ulong, float>();

    // Pickup feedback state: three pooled 2D one-shot voices, clips loaded per pickup type from
    // "SFX/Pickup*", plus the per-battle dedup set for consumed pickables (see the pickable render loop).
    protected readonly HashSet<uint> locallyConsumedPickableIds = new HashSet<uint>();
    private const int PICKUP_SFX_VOICE_COUNT = 3;
    private const int PICKUP_SFX_CHAIN_WINDOW_RDF = 48;
    private static readonly int[] PICKUP_SFX_COIN_CHAIN_SEMITONES = { 0, 2, 4, 7, 9 };
    private AudioSource[] pickupSfxVoices = null;
    private int pickupSfxNextVoice = 0;
    private readonly Dictionary<uint, AudioClip> pickupSfxClips = new Dictionary<uint, AudioClip>();
    private readonly HashSet<uint> pickupSfxLoadingTypes = new HashSet<uint>();
    private readonly Dictionary<uint, float> pickupSfxPendingPitch = new Dictionary<uint, float>();
    private int pickupSfxCoinChainStep = 0;
    private int pickupSfxLastCoinRdfId = -1;

    protected bool shouldDetectRealtimeRenderHistoryCorrection = false; // Not recommended to enable in production, it might have some memory performance impact.
    protected bool frameLogEnabled = false;

    public BGMSource bgmSource;

    /// <summary>
    /// Ambient track for this map, played once the battle becomes interactive if the scene's "BGMSource" has no clip
    /// authored. Addressable id under "BGM/..." (e.g. "Industrial"), set PER SCENE. Empty (the default) means "no
    /// ambient bed", so a map is silent rather than inheriting someone else's track.
    /// </summary>
    public string defaultBgmId = "";
    public Camera gameplayCamera;

    // [REMINDER] Lazily initialized from the first detected "gameplayCamera.orthographicSize" inside "cameraTrack",
    // i.e. a scene that never touches it keeps its authored zoom. Anything that wants to zoom the gameplay camera
    // (e.g. a story cutscene) can simply assign a new value; "cameraTrack" then lerps towards it every frame.
    public float targetCamOrthosize = 0f;
    protected bool camOrthosizeInitialized = false;

    [Header("Hit stun camera shake")]
    [SerializeField] protected float hitSelfStunShakeAmplitude = 0.0325f;
    [SerializeField] protected float hitSelfStunShakeFrequency = 13.0f;
    [SerializeField] protected int hitSelfStunShakeDurationFrames = PbPrimitivesOverride.BATTLE_DYNAMICS_FPS / 2;

    protected int hitSelfStunShakeFramesRemaining = 0;
    protected float hitSelfStunShakeSeed;

    protected float defaultGameplayCamZ = -10;
    protected float lineRendererZ = +5;
    protected float trapZ = 0;
    protected float triggerZ = 0;
    protected float pickableZ = 0;
    protected float characterZ = 0;
    protected float flyingCharacterZ = -1;
    protected float inplaceHpBarZ = +10;
    protected float bulletZ = -5;
    protected float footstepAttenuationZ = 200.0f;


    protected bool hideInplaceHpBars = false;

    protected WsReq cachedWsReqForStartRdf = new WsReq();

    public static PrimitiveConsts primitives = PbPrimitivesOverride.Instance.getUnderlying();
    protected static MapField<uint, CharacterConfig> characters = PbCharactersOverride.Instance.getUnderlying();
    protected static MapField<uint, DebuffConfig> debuffConfigs = PbDebuffsOverride.Instance.getUnderlying();

    protected const int pbBufferSizeLimit = (1 << 14);
    protected byte[] rdfFetchBuffer;
    protected byte[] ifdFetchBuffer;
    protected byte[] stepResultFetchBuffer;

    protected RenderFrame rdfHolder = new RenderFrame();
    protected InputFrameDownsync ifdHolder = new InputFrameDownsync();
    protected StepResult stepResultHolder = new StepResult();

    /// <summary>
    /// Read-only presentation view of a dynamic trap's current state for map-side visual effects
    /// (for example the HazyIdeal spring pads). Does not mutate battle state and is safe to call from LateUpdate.
    /// </summary>
    public bool tryGetCurrentTrapState(uint trapId, out TrapState state) {
        state = default(TrapState);
        var traps = rdfHolder.DynamicTraps;
        uint terminatingId = PbPrimitivesOverride.Instance.getUnderlying().TerminatingTrapId;
        for (int i = 0; i < traps.Count; i++) {
            var tp = traps[i];
            if (null == tp || terminatingId == tp.Id) break;
            if (tp.Id == trapId) {
                state = tp.TrapState;
                return true;
            }
        }
        return false;
    }

    protected int roomCapacity = 0;

    protected int preallocNpcCapacity = 32;
    protected int preallocBulletCapacity = 128;
    protected int battleDurationSeconds = 0, battleDurationFrames = 0;
    protected UIntPtr battle = UIntPtr.Zero;
    protected PlayerMetaInfo selfPlayerInfo = null;
    protected int settlementRdfId = -1;
    protected int csharpTimerRdfId = -1;
    public SelfBattleHeading selfBattleHeading;
    /// <summary>
    /// Boss HP heading. Spawned by the map controller (see "OfflineMapController.updateBossBattleHud") and hidden
    /// until an NPC whose species is in "bossSpeciesSet" has actually been activated. Left null on maps without one.
    /// </summary>
    public BossBattleHeading bossBattleHeading;
    public FocusLossPrompt focusLossPrompt;

    protected bool cameraRoundToPixel = true;

    public AbstractJoltMapController() {
        rdfFetchBuffer = new byte[pbBufferSizeLimit];
        ifdFetchBuffer = new byte[pbBufferSizeLimit];
        stepResultFetchBuffer = new byte[pbBufferSizeLimit];
    }

    enum DColor { red, yellow, orange, green, blue, black, white };

    [MonoPInvokeCallback(typeof(debugCallback))]
    static void OnDebugCallback(IntPtr request, int color, int size) {
        // Ptr to string
        string rawMsg = Marshal.PtrToStringAnsi(request, size);

        // Add Specified Color
        var coloredMsg = $"<color={((DColor)color)}>{rawMsg}</color>";
        Debug.Log(coloredMsg);
    }

    public BattleInputManager iptmgr;

    public static float InvSqrt32(float x) {
        float xhalf = 0.5f * x;
        int i = BitConverter.SingleToInt32Bits(x);
        i = 0x5f3759df - (i >> 1);
        x = BitConverter.Int32BitsToSingle(i);
        x = x * (1.5f - xhalf * x * x);
        return x;
    }

    public static double InvSqrt64(double x) {
        double xhalf = 0.5 * x;
        long i = BitConverter.DoubleToInt64Bits(x);
        i = 0x5fe6eb50c7b537a9 - (i >> 1);
        x = BitConverter.Int64BitsToDouble(i);
        x = x * (1.5 - xhalf * x * x);
        return x;
    }

    protected bool shouldInitJoltInfra = true;
    protected unsafe virtual void Start() {
        if (shouldInitJoltInfra) {
            JPH_Init(10 * 1024 * 1024);
            RegisterDebugCallback(OnDebugCallback);
            Debug.Log($"{this.GetType()}: Initialized Jolt resource allocators");
        }

        var primitivesBytes = PbPrimitivesOverride.Instance.getUnderlying().ToByteArray();
        fixed (byte* primitivesBytesPtr = primitivesBytes) {
            PrimitiveConsts_Init((char*)primitivesBytesPtr, primitivesBytes.Length);
            Debug.Log($"PrimitiveConsts_Init done");
        }
        if (preallocNpcCapacity < primitives.DefaultPreallocNpcCapacity) {
            preallocNpcCapacity = primitives.DefaultPreallocNpcCapacity;
        }
        if (preallocBulletCapacity < primitives.DefaultPreallocBulletCapacity) {
            preallocBulletCapacity = primitives.DefaultPreallocBulletCapacity;
        }

        var configConsts = new ConfigConsts { };
        configConsts.CharacterConfigs.Add(PbCharactersOverride.Instance.getUnderlying());
        configConsts.SkillConfigs.Add(PbSkillsOverride.Instance.getUnderlying());
        configConsts.BuffConfigs.Add(PbBuffsOverride.Instance.getUnderlying());
        configConsts.DebuffConfigs.Add(PbDebuffsOverride.Instance.getUnderlying());
        configConsts.TriggerConfigs.Add(PbTriggersOverride.Instance.getUnderlying());
        configConsts.TrapConfigs.Add(PbTrapsOverride.Instance.getUnderlying());
        configConsts.PickableConfigs.Add(PbPickablesOverride.Instance.getUnderlying());
        var configsBytes = configConsts.ToByteArray();
        fixed (byte* configsBytesPtr = configsBytes) {
            ConfigConsts_Init((char*)configsBytesPtr, configsBytes.Length);
            Debug.Log($"ConfigConsts_Init done");
        }

        Physics2D.simulationMode = SimulationMode2D.Script;
        QualitySettings.vSyncCount = 1;
        Application.targetFrameRate = -1; // Ignored by "vSyncCount = 1"
        Time.fixedDeltaTime = (1.0f / PbPrimitivesOverride.BATTLE_DYNAMICS_FPS); // Determines the frequency of calling "FixedUpdate"
        Application.SetStackTraceLogType(LogType.Log, StackTraceLogType.None);
        Application.SetStackTraceLogType(LogType.Warning, StackTraceLogType.None);
        Application.SetStackTraceLogType(LogType.Error, StackTraceLogType.None);
        Application.SetStackTraceLogType(LogType.Exception, StackTraceLogType.None);

        iptmgr.SetMap(this);

        if (null == sprDefaultMaterial) {
            sprDefaultMaterial = Resources.Load("DefaultSpriteLitMaterial") as Material;
        }
    }

    protected bool shouldShutdownJoltInfra = true;
    protected virtual void OnDestroy() {
        // clean up
        onBattleStopped();
        if (UIntPtr.Zero != battle) {
            APP_DestroyBattle(battle);
            battle = UIntPtr.Zero;
        }

        // [WARNING] DON'T call "JPH_Shutdown()" if you're transitioning from one "AbstractJoltMapController" instance to another using "Addressables.LoadSceneAsync(...)".
        if (shouldShutdownJoltInfra) {
            bool shutdownRes = JPH_Shutdown();
            Debug.Log($"{this.GetType()}: Jolt infra shutdown result = {shutdownRes}");
        }
    }

    protected bool lazyInitDebugColliderAnimPool(int rdfId) {
        if (null != debugColliderAnimPool) return true;
        debugColliderAnimPool = new JoltDebugColliderAnimPool(this);
        debugColliderAnimPool.ResetUponBattlePreparation(rdfId);
        debugColliderAnimPool.SetGeometricConsts(effInftyFar, bulletZ);
        return true;
    }

    protected virtual void preallocateFrontendOnlyHolders(int specifiedLayer = -1) {
        shouldShakeCamera = false;
        forceCameraTeleport = false;
        skipInterpolation = false;
        clearParalyzeVfxCache();

        //---------------------------------------------FRONTEND USE ONLY SEPERARTION---------------------------------------------
        triggerUdToConfigFromTiled = new Dictionary<ulong, TriggerConfigFromTiled>();
        trapUdToConfigFromTiled = new Dictionary<ulong, TrapConfigFromTiled>();

        playerAnimPool = new JoltCharacterAnimPool(this, chMaterial);
        npcAnimPool = new JoltCharacterAnimPool(this, chMaterial);
        bulletAnimPool = new JoltBulletAnimPool(this, blMaterial);
        trapAnimPool = new JoltTrapAnimPool(this, sprDefaultMaterial);
        triggerAnimPool = new JoltTriggerAnimPool(this, sprDefaultMaterial);
        inplaceHpBarAnimPool = new JoltInplaceHpBarAnimPool(this);
        aimingRayAnimPool = new JoltAimingRayAnimPool(this);
        pickableAnimPool = new JoltPickableAnimPool(this, sprDefaultMaterial);
        gameplayBtnsHintAnimPool = new GameplayBtnsHintAnimPool(this);
        sfxSourceAnimPool = new SFXSourceAnimPool(this);

        playerAnimPool.ResetUponBattlePreparation(-1);
        npcAnimPool.ResetUponBattlePreparation(-1);
        bulletAnimPool.ResetUponBattlePreparation(-1);
        trapAnimPool.ResetUponBattlePreparation(-1);
        triggerAnimPool.ResetUponBattlePreparation(-1);
        inplaceHpBarAnimPool.ResetUponBattlePreparation(-1);
        aimingRayAnimPool.ResetUponBattlePreparation(-1);
        pickableAnimPool.ResetUponBattlePreparation(-1);
        gameplayBtnsHintAnimPool.ResetUponBattlePreparation(-1);
        sfxSourceAnimPool.ResetUponBattlePreparation(-1);
        locallyConsumedPickableIds.Clear();
        pickupSfxCoinChainStep = 0;
        pickupSfxLastCoinRdfId = -1;
        pickupSfxPendingPitch.Clear();
        var pktsForSfx = PbPrimitivesOverride.Instance.getUnderlying().Pkts;
        ensurePickupSfxClipLoaded(pktsForSfx.Coin);
        ensurePickupSfxClipLoaded(pktsForSfx.DragonCrystal);
        ensurePickupSfxClipLoaded(pktsForSfx.HpSmall);
        ensurePickupSfxClipLoaded(pktsForSfx.MpSmall);
        JoltCharacterAnimController.clearRetiredDeadNpcs();

        if (debugDrawingEnabled && null != debugColliderPrefab) {
            lazyInitDebugColliderAnimPool(-1);
        }
    }

    protected string ArrToString(uint[] speciesIdList) {
        var ret = "";
        for (int i = 0; i < speciesIdList.Length; i++) {
            ret += speciesIdList[i].ToString();
            if (i < speciesIdList.Length - 1) ret += ", ";
        }
        return ret;
    }

    public GameObject loadCharacterPrefab(CharacterConfig chConfig) {
        string path = $"JoltChPrefabs/{chConfig.SpeciesName}";
        var go = Addressables.LoadAssetAsync<GameObject>(path).WaitForCompletion();
        if (null == go) {
            UnityEngine.Debug.LogError($"[DIAG] loadCharacterPrefab: Addressables returned NULL for address '{path}' (speciesId={chConfig.SpeciesId})");
        }
        return go;
    }

    public GameObject loadBulletPrefab(BulletConfig bulletConfig) {
        string path = $"JoltBulletPrefabs/{bulletConfig.AnimName}";
        return Addressables.LoadAssetAsync<GameObject>(path).WaitForCompletion();
    }

    public GameObject loadTrapPrefab(TrapConfigFromTiled trapConfigFromTiled) {
        var effName = trapConfigFromTiled.Name;
        if (String.IsNullOrEmpty(effName)) {
            var trapConfig = PbTrapsOverride.Instance.getUnderlying()[trapConfigFromTiled.Tpt];
            effName = trapConfig.Name;
        }
        string path = $"JoltTpPrefabs/{effName}";
        return Addressables.LoadAssetAsync<GameObject>(path).WaitForCompletion();
    }

    public GameObject loadTriggerPrefab(TriggerConfigFromTiled triggerConfigFromTiled) {
        var effName = triggerConfigFromTiled.Name;
        if (String.IsNullOrEmpty(effName)) {
            if (PbTriggersOverride.Instance.getUnderlying().ContainsKey(triggerConfigFromTiled.Trt)) {
                var triggerConfig = PbTriggersOverride.Instance.getUnderlying()[triggerConfigFromTiled.Trt];
                effName = triggerConfig.Name;
            }
        }
        string path = $"JoltTrPrefabs/{effName}";
        return Addressables.LoadAssetAsync<GameObject>(path).WaitForCompletion();
    }

    public GameObject loadPickablePrefab(PickableConfig pickableConfig) {
        var pkConfig = PbPickablesOverride.Instance.getUnderlying()[pickableConfig.PickupType];
        string path = $"JoltPkPrefabs/{pkConfig.ActiveAnimName}";
        GameObject prefab = null;
        try {
            prefab = Addressables.LoadAssetAsync<GameObject>(path).WaitForCompletion();
        } catch (System.Exception ex) {
            Debug.LogError($"[loadPickablePrefab] failed to load \"{path}\" (pickupType={pickableConfig.PickupType}, ActiveAnimName=\"{pkConfig.ActiveAnimName}\"): {ex.Message}");
        }
        if (null == prefab) {
            // Reporting this as an error, not a warning: the fallback below keeps the battle running
            // but shows the HP bottle, so a mis-wired pickable otherwise reads as an art bug.
            Debug.LogError($"[loadPickablePrefab] no prefab at \"{path}\" (pickupType={pickableConfig.PickupType}); rendering \"JoltPkPrefabs/HpSmall\" instead. Register the asset in Addressables -- \"Avalon/Validate Pickable Prefabs\" lists every miss.");
            try {
                prefab = Addressables.LoadAssetAsync<GameObject>("JoltPkPrefabs/HpSmall").WaitForCompletion();
            } catch (System.Exception ex) {
                Debug.LogError($"[loadPickablePrefab] fallback prefab also failed to load: {ex.Message}");
            }
        }
        return prefab;
    }

    private static string pickupSfxAddressForType(uint pickupType) {
        var pkts = PbPrimitivesOverride.Instance.getUnderlying().Pkts;
        if (pickupType == pkts.Coin) return "SFX/PickupCoin";
        if (pickupType == pkts.DragonCrystal) return "SFX/PickupCrystal";
        if (pickupType == pkts.HpSmall) return "SFX/PickupHp";
        if (pickupType == pkts.MpSmall) return "SFX/PickupMp";
        return "SFX/Pickup1";
    }

    private void ensurePickupSfxClipLoaded(uint pickupType) {
        if (pickupSfxClips.ContainsKey(pickupType) || pickupSfxLoadingTypes.Contains(pickupType)) return;
        string address = pickupSfxAddressForType(pickupType);
        pickupSfxLoadingTypes.Add(pickupType);
        Addressables.LoadAssetAsync<AudioClip>(address).Completed += (handle) => {
            pickupSfxLoadingTypes.Remove(pickupType);
            var clip = handle.Result;
            if (null == clip) {
                Debug.LogWarning($"[pickupSfx] \"{address}\" failed to load; pickup sound disabled for type {pickupType}.");
                return;
            }
            pickupSfxClips[pickupType] = clip;
            float pendingPitch;
            if (pickupSfxPendingPitch.TryGetValue(pickupType, out pendingPitch)) {
                pickupSfxPendingPitch.Remove(pickupType);
                playPickupSfxClip(clip, pendingPitch);
            }
        };
    }

    private void playPickupSfxClip(AudioClip clip, float pitch) {
        if (null == pickupSfxVoices) {
            pickupSfxVoices = new AudioSource[PICKUP_SFX_VOICE_COUNT];
            for (int i = 0; i < PICKUP_SFX_VOICE_COUNT; i++) {
                var source = gameObject.AddComponent<AudioSource>();
                source.playOnAwake = false;
                source.spatialBlend = 0f;
                pickupSfxVoices[i] = source;
            }
        }
        // Round-robin over a fixed pool: the next coin stops the oldest voice instead of stacking without bound.
        var voice = pickupSfxVoices[pickupSfxNextVoice];
        pickupSfxNextVoice = (pickupSfxNextVoice + 1) % pickupSfxVoices.Length;
        if (voice.isPlaying) voice.Stop();
        voice.pitch = pitch;
        voice.volume = PlayerSettingsManager.Instance.GetSfxVolume() * SFXSourceAnimController.ResolveClipGain(clip.name);
        voice.PlayOneShot(clip);
    }

    /// <summary>
    /// Plays the pickup's own clip. Consecutive coins inside "PICKUP_SFX_CHAIN_WINDOW_RDF" climb a short
    /// semitone ladder, so a trail of coins reads as a rising phrase rather than the same sample stacked.
    /// A clip that is still loading keeps only the latest pending pitch for its type; the pool preloads all
    /// four common types when the battle is prepared.
    /// </summary>
    protected void playPickupSfx(uint pickupType, int currRdfId) {
        var pkts = PbPrimitivesOverride.Instance.getUnderlying().Pkts;
        float pitch = 1f;
        if (pickupType == pkts.Coin) {
            if (0 <= pickupSfxLastCoinRdfId && currRdfId >= pickupSfxLastCoinRdfId
                && currRdfId - pickupSfxLastCoinRdfId <= PICKUP_SFX_CHAIN_WINDOW_RDF) {
                pickupSfxCoinChainStep = (pickupSfxCoinChainStep + 1) % PICKUP_SFX_COIN_CHAIN_SEMITONES.Length;
            } else {
                pickupSfxCoinChainStep = 0;
            }
            pickupSfxLastCoinRdfId = currRdfId;
            pitch = Mathf.Pow(2f, PICKUP_SFX_COIN_CHAIN_SEMITONES[pickupSfxCoinChainStep] / 12f);
        }
        AudioClip clip;
        if (pickupSfxClips.TryGetValue(pickupType, out clip)) {
            playPickupSfxClip(clip, pitch);
        } else {
            pickupSfxPendingPitch[pickupType] = pitch;
            ensurePickupSfxClipLoaded(pickupType);
        }
    }

    public GameObject loadInplaceHpBarPrefab(CharacterConfig chConfig) {
        return inplaceHpBarPrefab;
    }

    // Startup effects hover clear of the target's drawn sprite, which can extend well above the physics capsule.
    private bool tryGetCharacterSpriteTopY(ulong characterUd, out float topY) {
        topY = 0f;
        JoltCharacterAnimController animCtrl = null;
        if (null == playerAnimPool || !playerAnimPool.TryGetActiveAnimNode(characterUd, out animCtrl)) {
            if (null == npcAnimPool || !npcAnimPool.TryGetActiveAnimNode(characterUd, out animCtrl)) {
                return false;
            }
        }
        var renderer = animCtrl.GetComponent<SpriteRenderer>();
        if (null == renderer || !renderer.enabled || null == renderer.sprite) {
            return false;
        }
        topY = renderer.bounds.max.y;
        return true;
    }

    // Colour source for an aiming ray: the offender's own team, straight off the synced downsync.
    protected uint resolveBulletTeamIdOfUd(ulong ud) {
        if (activeChdDictionary.ContainsKey(ud)) {
            return (uint)activeChdDictionary[ud].BulletTeamId;
        }
        return 0;
    }
    public GameObject loadAimingRayPrefab() {
        return aimingRayPrefab;
    }

    public GameObject loadGameplayBtnsHintPrefab() {
        return gameplayBtnsHintPrefab;
    }

    protected virtual void onBattleStopped() {
        resetReflectingPoolTransientState();
        clearParalyzeVfxCache();
        enableBattleInput(false);
        thunderBoltStartupAnchorYByOffenderUd.Clear();
        if (null != triggerUdToConfigFromTiled) {
            triggerUdToConfigFromTiled.Clear();
        }
        if (null != trapUdToConfigFromTiled) {
            trapUdToConfigFromTiled.Clear();
        }
        if (UIntPtr.Zero != battle) {
            APP_ClearBattle(battle);
            // [REMINDER] Only call "battle = UIntPtr.Zero" after "APP_DestroyBattle(battle)". 
        }
        battleState = PbPrimitivesOverride.ROOM_STATE_STOPPED;
        battleResultIsSet = false;
        csharpTimerRdfId = -1;
        PreemptRenderFrameBeforeMerge(rdfHolder, PbPrimitivesOverride.Instance.getUnderlying());
    }

    protected void enableBattleInput(bool yesOrNo) {
        if (null == iptmgr) return;
        if (false == yesOrNo && !iptmgr.gameObject.activeSelf) return;
        if (iptmgr.enable(yesOrNo)) {
            iptmgr.gameObject.SetActive(yesOrNo);
            iptmgr.TogglePlayerInput(yesOrNo);
        }
    }

    // --- Reflecting Pool wish (shared Story/Arena representation; see BaseBattle's TRT_REFLECTING_POOL) ---
    protected virtual bool useArenaReflectingPoolRehearsal => false;
    protected virtual bool useTeamCues => true;
    protected ReflectingPoolPanel arenaReflectingPoolPanel = null;
    // The trigger whose window this panel projects. The latch captures it when a choice/cancel is submitted so a
    // retry can never target a later window opened on another shrine while the purchase tween was running.
    protected int reflectingPoolOpenTriggerId = -1;
    // Set when a cancel/confirm is queued: suppress the card while that command is encoded/applied and, if an owner
    // snapshot dropped it, retry it against the same submitted trigger window. Not armed by zero/unsubmitted input;
    // see "isReflectingPoolCloseAckPending" for why a different window must not receive the old choice.
    protected bool reflectingPoolAwaitingCloseAck = false;
    private const int REFLECTING_POOL_CLOSE_ACK_RETRIES = 3;
    private int reflectingPoolCloseAckRetriesLeft = 0;
    private int reflectingPoolCloseAckRetryChoiceIndex = -1;
    private int reflectingPoolCloseAckTriggerId = -1;
    protected int reflectingPoolLastPurchasedIndex = -1;

    /// <summary>
    /// Drops the card, close-ack latch and queued wish command at battle start/stop. After either boundary no applied
    /// RenderFrame is guaranteed to arrive, so "onAppliedRdf" cannot be relied on to release them.
    /// </summary>
    protected void resetReflectingPoolTransientState() {
        reflectingPoolOpenTriggerId = -1;
        reflectingPoolAwaitingCloseAck = false;
        reflectingPoolCloseAckRetriesLeft = 0;
        reflectingPoolCloseAckRetryChoiceIndex = -1;
        reflectingPoolCloseAckTriggerId = -1;
        reflectingPoolLastPurchasedIndex = -1;
        closeReflectingPoolPanelForLifecycleReset();
        if (null != iptmgr) {
            iptmgr.ClearReflectingPoolCommand();
            iptmgr.SetCancelActionSuppressed(false);
        }
    }

    /// <summary>Closes the active mode's card without re-enabling battle input; the lifecycle caller decides that.</summary>
    protected virtual void closeReflectingPoolPanelForLifecycleReset() {
        CloseArenaReflectingPoolPanel();
    }

    /// <summary>
    /// True while a queued close command or its delayed-input window is still pending and the committed frame still
    /// shows the same self-owned trigger window that was open when the command was submitted. The latch is armed when
    /// the command is queued, not after the purchase tween, so its target RDF is never stale relative to submission.
    /// Once the target RDF is reached, an open same window means the timeline discarded the command (rollback/rejoin
    /// or forced confirm), so retry while retries remain. A different window (for example a second shrine opened
    /// during the tween) is not a match; release the latch and let the card be re-derived instead of auto-submitting
    /// the old choice into it.
    /// Only a submitted choice/cancel arms this latch. Zero input is a native no-op, so a forced-confirmed zero cannot
    /// dismiss an already-open window or consume the still-pending choice.
    /// </summary>
    protected bool isReflectingPoolCloseAckPending(RenderFrame rdf) {
        if (!reflectingPoolAwaitingCloseAck) return false;
        var currentOpenTrigger = FindSelfOwnedReflectingPoolTrigger(rdf);
        int currentTriggerId = null != currentOpenTrigger ? (int)currentOpenTrigger.Id : -1;
        bool windowStillOpen = ReflectingPoolCloseAckPolicy.MatchesWindow(reflectingPoolCloseAckTriggerId, currentTriggerId);
        bool closeCommandPending = null != iptmgr && iptmgr.HasPendingReflectingPoolCommand;
        int targetRdfId = null != iptmgr ? iptmgr.ReflectingPoolCommandTargetRdfId : -1;
        if (ReflectingPoolCloseAckPolicy.ShouldHold(windowStillOpen, closeCommandPending, targetRdfId, rdf.Id)) return true;
        // Accepted P2P forced-confirm trade-off (generic to any unconfirmed IFD): owner snapshots can freeze a
        // prefabbed IFD carrying our submitted wish choice/cancel -- on disconnect/rejoin, a freeze-avalanche
        // broadcast, or severe jitter. Zero input is a no-op, so an open card is not closed by it; retry the submitted
        // command within the bounded window, but only against the trigger window captured at submission.
        if (null != iptmgr && ReflectingPoolCloseAckPolicy.ShouldRetry(windowStillOpen, closeCommandPending, targetRdfId, rdf.Id, reflectingPoolCloseAckRetriesLeft)) {
            --reflectingPoolCloseAckRetriesLeft;
            if (reflectingPoolCloseAckRetryChoiceIndex >= 0) {
                iptmgr.QueueReflectingPoolChoice(reflectingPoolCloseAckRetryChoiceIndex);
            } else {
                iptmgr.QueueReflectingPoolCancel();
            }
            Debug.LogWarning($"[ReflectingPool] close command not visible at target rdfId={targetRdfId}; retrying ({reflectingPoolCloseAckRetriesLeft} retries left)");
            return true;
        }
        reflectingPoolAwaitingCloseAck = false;
        reflectingPoolCloseAckRetriesLeft = 0;
        reflectingPoolCloseAckRetryChoiceIndex = -1;
        reflectingPoolCloseAckTriggerId = -1;
        return false;
    }

    protected void armReflectingPoolCloseAck(bool purchased) {
        reflectingPoolAwaitingCloseAck = true;
        reflectingPoolCloseAckTriggerId = reflectingPoolOpenTriggerId;
        reflectingPoolCloseAckRetriesLeft = REFLECTING_POOL_CLOSE_ACK_RETRIES;
        reflectingPoolCloseAckRetryChoiceIndex = purchased ? reflectingPoolLastPurchasedIndex : -1;
        reflectingPoolLastPurchasedIndex = -1;
    }

    protected Trigger FindSelfOwnedReflectingPoolTrigger(RenderFrame rdf) {
        if (null == rdf || null == rdf.Triggers) return null;
        ulong selfUd = GetSelfUd();
        for (int k = 0; k < rdf.TriggerCount; k++) {
            var trig = rdf.Triggers[k];
            if (trig == null) continue;
            if (ReflectingPoolConsts.Trt == trig.Trt
                && TriggerState.TrCoolingDown == trig.State
                && trig.OffenderUd == selfUd) {
                return trig;
            }
        }
        return null;
    }

    protected CharacterDownsync FindSelfReflectingPoolChd(RenderFrame rdf) {
        if (null == rdf || null == rdf.Players) return null;
        for (int k = 0; k < rdf.Players.Count; k++) {
            var p = rdf.Players[k];
            if (null != p && p.JoinIndex == selfJoinIndex) return p.Chd;
        }
        return null;
    }

    protected bool IsReflectingPoolOptionOwned(RenderFrame rdf, int optionIdx) {
        var chd = FindSelfReflectingPoolChd(rdf);
        if (null == chd || optionIdx < 0 || optionIdx >= C2ShrineCatalog.Bits.Length) return false;
        return 0 != (chd.AttrPowerupState & C2ShrineCatalog.Bits[optionIdx]);
    }

    protected bool IsReflectingPoolSuperUpgradeAvailable(RenderFrame rdf) {
        var chd = FindSelfReflectingPoolChd(rdf);
        if (null == chd || null == chd.SuperAtkGauge) return false;
        if (!characters.TryGetValue(chd.SpeciesId, out var chConfig) || null == chConfig) return false;
        var gaugeCfg = PbBuilders.ResolveSuperAtkGauge(chConfig, chd.SkillTreeState);
        return null != gaugeCfg && chd.SuperAtkGauge.Quota < gaugeCfg.Quota;
    }

    /// <summary>
    /// Called at the end of each applied RenderFrame. Arena derives the rehearsal card purely from the committed
    /// Trigger window (no pause, no dim/scrim, top-left compact card; gameplay movement/combat input stays live while
    /// it is open and only the generic pause/cancel action is suppressed so Esc/Select cancels the card instead of
    /// opening the settings menu).
    /// Rollback/rejoin therefore re-derives the card once the in-flight close command is consumed or its window is
    /// gone. An unsubmitted card is not affected by zero-input force-confirmation: its visibility is solely the
    /// committed window. Story overrides "onAppliedRdf" with its paused + wallet flow.
    /// </summary>
    protected virtual void onAppliedRdf(RenderFrame rdf) {
        if (!useArenaReflectingPoolRehearsal) return;
        if (isReflectingPoolCloseAckPending(rdf)) return;
        if (null != arenaReflectingPoolPanel) {
            if (!arenaReflectingPoolPanel.IsDismissing && null == FindSelfOwnedReflectingPoolTrigger(rdf)) {
                CloseArenaReflectingPoolPanel(); // rollback/resync dropped the window: no cancel bits needed
            }
            return;
        }
        var openTrigger = FindSelfOwnedReflectingPoolTrigger(rdf);
        if (null != openTrigger) {
            OpenArenaReflectingPoolPanel(openTrigger);
        }
    }

    private void OpenArenaReflectingPoolPanel(Trigger trigger) {
        if (null != arenaReflectingPoolPanel) return;
        if (null == trigger) return;
        reflectingPoolOpenTriggerId = (int)trigger.Id;
        // Simulation AND local gameplay input keep running (Arena is real-time). Only the generic pause/cancel action is
        // suppressed while the card is open so Esc/Select is consumed as "cancel wish" by the panel, not "open settings".
        if (null != iptmgr) iptmgr.SetCancelActionSuppressed(true);
        TMP_FontAsset font = (null != selfBattleHeading && null != selfBattleHeading.coinCountTmp)
            ? selfBattleHeading.coinCountTmp.font : null;
        Sprite coinSprite = (null != selfBattleHeading) ? selfBattleHeading.GetCoinIconSprite() : null;
        var go = new GameObject("ReflectingPoolPanel_Arena");
        arenaReflectingPoolPanel = go.AddComponent<ReflectingPoolPanel>();
        reflectingPoolLastPurchasedIndex = -1;
        arenaReflectingPoolPanel.Show(true, font, coinSprite,
            () => 0u, () => 0u,
            idx => IsReflectingPoolOptionOwned(rdfHolder, idx),
            idx => {
                if (null == iptmgr || idx < 0 || idx >= 3) return false;
                if (IsReflectingPoolOptionOwned(rdfHolder, idx)) return false;
                if (idx == C2ShrineCatalog.SuperCharge && !IsReflectingPoolSuperUpgradeAvailable(rdfHolder)) return false;
                iptmgr.QueueReflectingPoolChoice(idx);
                reflectingPoolLastPurchasedIndex = idx;
                armReflectingPoolCloseAck(true); // At submission: the 1s close tween must not make targetRdf stale.
                Debug.Log($"[ReflectingPool] arena choice queued: {C2ShrineCatalog.Title(idx)} (free rehearsal)");
                return true;
            },
            () => IsReflectingPoolSuperUpgradeAvailable(rdfHolder),
            purchased => {
                if (!purchased && null != iptmgr) {
                    iptmgr.QueueReflectingPoolCancel();
                    armReflectingPoolCloseAck(false);
                }
                CloseArenaReflectingPoolPanel();
            });
    }

    private void CloseArenaReflectingPoolPanel() {
        var panel = arenaReflectingPoolPanel;
        arenaReflectingPoolPanel = null;
        reflectingPoolOpenTriggerId = -1;
        if (null != panel) Destroy(panel.gameObject);
        if (null != selfBattleHeading) selfBattleHeading.SetReflectingPoolCoinHighlight(false);
        if (null != iptmgr) iptmgr.SetCancelActionSuppressed(false);
    }

    protected void patchStartRdf(RenderFrame srcRdf, RenderFrame dstRdf) {
        for (int i = 0; i < roomCapacity; i++) {
            if (selfPlayerInfo.JoinIndex == i + 1) {
                continue;
            }
            var srcPlayer = srcRdf.Players[i];
            if (PbPrimitivesOverride.SPECIES_NONE_CH == srcPlayer.Chd.SpeciesId) continue;

            var dstPlayer = dstRdf.Players[i];

            Bindings.PreemptPlayerCharacterDownsyncBeforeMerge(dstPlayer, PbPrimitivesOverride.Instance.getUnderlying());
            dstPlayer.MergeFrom(srcPlayer);
        }
    }

    protected virtual WsReq createSelfParsedStartRdf(uint[] speciesIdList) {
        Debug.Log($"createSelfParsedStartRdf with speciesIdList={ArrToString(speciesIdList)} for selfJoinIndex={selfJoinIndex}");
        resetReflectingPoolTransientState();
        triggerUdToConfigFromTiled.Clear();
        trapUdToConfigFromTiled.Clear();

        var grid = underlyingMap.GetComponent<Grid>();
        uint pickableIdCounter = 1;
        uint npcIdCounter = 1;
        uint dynamicTrapCount = 0;
        uint triggerCount = 0;

        var mapProps = underlyingMap.GetComponent<LevelPlaceholder>();
        if (mapProps.durationSeconds.configured) {
            battleDurationSeconds = mapProps.durationSeconds.value;
            battleDurationFrames = battleDurationSeconds * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
        } else {
            battleDurationFrames = PbPrimitivesOverride.Instance.getUnderlying().MagicRdfCntInfinite;
            battleDurationSeconds = battleDurationFrames / PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
        }

        WsReq result = new WsReq();
        var startRdf = NewPreallocatedRdf(roomCapacity, preallocNpcCapacity, 128, primitives);
        startRdf.BulletIdCounter = 1;
        startRdf.Id = primitives.StartingRenderFrameId;

        foreach (Transform child in grid.transform) {
            if (!child.gameObject.activeSelf) {
                continue;
            }
            var mapLayerMeta = child.GetComponent<MapLayer>();
            if (null == mapLayerMeta) {
                continue;
            }
            switch (mapLayerMeta.primaryLayerType) {
                case MapLayerType.Background:
                case MapLayerType.Foreground:
                    var parallaxEffect = child.gameObject.AddComponent<ParallaxEffect>();
                    parallaxEffect.SetParallaxAmount(mapLayerMeta.xParallaxFactor, mapLayerMeta.yParallaxFactor, gameplayCamera);
                    break;
                case MapLayerType.Barrier:
                case MapLayerType.Obstacle:
                    // Obstacles are ordinary static blockers for characters, bullets and pickables.
                    // Their hard-pushback marker is consumed by the native filter as "dynamic traps
                    // pass through", which is what lets foreground cover hide a trap spawn area.
                    bool isTrapPassableObstacle = (MapLayerType.Obstacle == mapLayerMeta.primaryLayerType);
                    /*
                    // [REMINDER] The "CompositeCollider2D" was once supported, but now intentionally removed due to being too special when compared with the parsing of "Trap" and "Trigger" layers.

                    var colliderOptions = mapLayerMeta.colliderOptions;
                    var unifiedColliderAttr = new BarrierColliderAttr {
                        ProvidesSlipJump = colliderOptions.providesSlipJump,
                        ProvidesStairsP = colliderOptions.providesStairsP,
                        ProvidesStairsN = colliderOptions.providesStairsN,
                        ProhibitsWallGrabbing = !colliderOptions.providesWallGrabbing,
                    };
                    var compositeCollider2D = child.GetComponent<CompositeCollider2D>();
                    if (null != compositeCollider2D) {
                        for (int i = 0; i < compositeCollider2D.pathCount; i++) {
                            int pathPointCnt = compositeCollider2D.GetPathPointCount(i);
                            Vector2[] points = new Vector2[pathPointCnt];
                            compositeCollider2D.GetPath(i, points);
                            var barrierCollider = new SerializedBarrierCollider {
                                Polygon = new SerializableConvexPolygon { }.AddPoints(points.Select(point => new PbVec2 { X = point.x, Y = point.y }).ToList()),
                                Attr = unifiedColliderAttr,
                            };
                            result.SerializedBarriers.Add(barrierCollider);
                        }
                    }
                    */
                    foreach (Transform shapeChild in child) {
                        if (!shapeChild.gameObject.activeSelf) {
                            continue;
                        }
                        var serializedConvexPolygon = MapLayer.parseSerializableConvexPolygon(shapeChild);
                        var colliderAttr = new BarrierColliderAttr {
                            ProvidesSlipJump = false,
                            ProvidesStairsP = false,
                            ProvidesStairsN = false,
                            ProhibitsWallGrabbing = true,
                            ProvidesHardPushback = isTrapPassableObstacle,
                        };
                        var barrierPlaceholder = shapeChild.GetComponent<BarrierPlaceholder>();
                        if (null != barrierPlaceholder) {
                            var colliderOptions = barrierPlaceholder.colliderOptions;
                            colliderAttr.ProvidesSlipJump = colliderOptions.providesSlipJump;
                            colliderAttr.ProvidesStairsP = colliderOptions.providesStairsP;
                            colliderAttr.ProvidesStairsN = colliderOptions.providesStairsN;
                            colliderAttr.ProhibitsWallGrabbing = !colliderOptions.providesWallGrabbing;

                            if (barrierPlaceholder.particleBlocking) {
                                EnsureParticleBlockerCollider(child, shapeChild);
                            }
                        }
                        if (null != serializedConvexPolygon) {
                            var barrierCollider = new SerializedBarrierCollider {
                                Polygon = serializedConvexPolygon,
                                Attr = colliderAttr,
                            };
                            result.SerializedBarriers.Add(barrierCollider);
                        }
                    }
                    break;
                case MapLayerType.Player:
                    foreach (Transform playerChild in child) {
                        if (!playerChild.gameObject.activeSelf) {
                            continue;
                        }
                        var playerPlaceholder = playerChild.GetComponent<PlayerPlaceholder>();
                        var characterOptions = playerPlaceholder.characterOptions;
                        var teamIdVal = characterOptions.teamId;
                        int j = teamIdVal - 1;
                        if (j >= speciesIdList.Length) {
                            continue;
                        }
                        uint speciesId = speciesIdList[j];

                        if (teamIdVal != selfPlayerInfo.JoinIndex && speciesId == PbPrimitivesOverride.SPECIES_NONE_CH) {
                            continue; // [TODO] Use a dedicated "joinIndex" property!
                        }
                        var playerChd = startRdf.Players[j];
                        var chd = playerChd.Chd;
                        PreemptCharacterDownsyncBeforeMerge(chd, PbPrimitivesOverride.Instance.getUnderlying());
                        parseCharacterDownsync(playerChild, speciesId, characterOptions, ref chd);

                        uint joinIndex = (uint)(j + 1);
                        playerChd.JoinIndex = joinIndex;
                        playerChd.RevivalX = chd.X;
                        playerChd.RevivalY = chd.Y;
                        playerChd.RevivalQX = chd.QX;
                        playerChd.RevivalQY = chd.QY;
                        playerChd.RevivalQZ = chd.QZ;
                        playerChd.RevivalQW = chd.QW;
                    }
                    Destroy(child.gameObject); // Delete the whole "ObjectLayer"
                    break;
                case MapLayerType.Npc:
                    foreach (Transform npcChild in child) {
                        if (!npcChild.gameObject.activeSelf) {
                            continue;
                        }
                        var npcPlaceholder = npcChild.GetComponent<NpcPlaceholder>();
                        var characterOptions = npcPlaceholder.characterOptions;
                        var teamIdVal = characterOptions.teamId;
                        var characterConfig = PbCharactersOverride.Instance.GetCharacterConfig(npcChild.name);
                        uint speciesId = characterConfig.SpeciesId;

                        int npcArrIdx = (int)(npcIdCounter - 1);
                        var npc = startRdf.Npcs[npcArrIdx];

                        npc.Id = npcIdCounter++;
                        npc.GoalAsNpc = npcPlaceholder.initGoal;
                        npc.PublishingToTriggerIdUponExhausted = npcPlaceholder.publishingToTriggerIdUponExhausted;
                        npc.SubscribesToTriggerId = npcPlaceholder.subscribesToTriggerId;
                        npc.IsMainTowerOfTeam = npcPlaceholder.isMainTowerOfTeam;
                        var chd = npc.Chd;
                        PreemptCharacterDownsyncBeforeMerge(chd, PbPrimitivesOverride.Instance.getUnderlying());
                        parseCharacterDownsync(npcChild, speciesId, characterOptions, ref chd);
                        if (primitives.TerminatingTriggerId != npc.SubscribesToTriggerId) {
                            chd.ChState = CharacterState.Dimmed;
                        }
                    }
                    Destroy(child.gameObject); // Delete the whole "ObjectLayer"
                    break;
                case MapLayerType.Trap:
                    foreach (Transform trapChild in child) {
                        if (!trapChild.gameObject.activeSelf) {
                            continue;
                        }
                        var (trap, configFromTiled) = parseTrap(trapChild);
                        /*
                        [REMINDER] "NewPreallocatedRdf" preallocates "DefaultPreallocTrapCapacity" trap slots (each
                        carrying the terminating id), so a map-placed trap overwrites its slot instead of appending
                        with "Add" -- otherwise "DynamicTrapCount" would count from index 0 while the slots 0..N-1
                        stay "terminating". Overflowing the preallocated capacity appends (parse-time, single-threaded).
                        */
                        if ((int)dynamicTrapCount < startRdf.DynamicTraps.Count) {
                            startRdf.DynamicTraps[(int)dynamicTrapCount] = trap;
                        } else {
                            startRdf.DynamicTraps.Add(trap);
                        }
                        result.TrapConfigFromTileList.Add(configFromTiled);
                        var ud = APP_CalcTrapUserData(trap.Id);
                        trapUdToConfigFromTiled[ud] = configFromTiled;
                        dynamicTrapCount++;
                    }
                    Destroy(child.gameObject); // Delete the whole "ObjectLayer"
                    break;
                case MapLayerType.Pickable:
                    foreach (Transform pkChild in child) {
                        if (!pkChild.gameObject.activeSelf) {
                            continue;
                        }
                        var pickablePlaceholder = pkChild.GetComponent<PickablePlaceholder>();
                        if (null == pickablePlaceholder) {
                            Debug.LogWarning($"[createSelfParsedStartRdf] child \"{pkChild.name}\" of the Pickable layer has no PickablePlaceholder, skipped.");
                            continue;
                        }
                        /*
                        [REMINDER] "NewPreallocatedRdf" preallocates "DefaultPreallocPickableCapacity" pickable slots
                        (each carrying the terminating id), so a map-placed pickable MUST overwrite its slot instead
                        of appending with "Add" -- otherwise the array grows past the prealloc'd region while
                        "PickableCount" still counts from index 0, and index 0..N-1 would stay "terminating".
                        Overflowing the preallocated capacity falls back to appending at parse time (single-threaded);
                        the ring frames are sized from the start rdf's counts in "preallocateRdfArrays", so the copy
                        keeps the excess too. The per-rdf spawn path never appends: it reports an overflow instead.
                        */
                        int pickableArrIdx = (int)(pickableIdCounter - 1);
                        var builtPickable = pickablePlaceholder.BuildPickable(pickableIdCounter++);
                        if (pickableArrIdx < startRdf.Pickables.Count) {
                            startRdf.Pickables[pickableArrIdx] = builtPickable;
                        } else {
                            startRdf.Pickables.Add(builtPickable);
                        }
                    }
                    Destroy(child.gameObject); // Delete the whole "ObjectLayer"
                    break;
                case MapLayerType.Trigger:
                    // [NOTE] Triggers may be filed under intermediate containers ("CamTriggers", "StoryTriggers", ...)
                    // purely for readability in the hierarchy, so this walks the layer recursively rather than only its
                    // direct children. The selector is the "TriggerPlaceholder" component, not the depth, which is what
                    // lets a plain container sit in between without being mistaken for a trigger itself.
                    foreach (var triggerPlaceholder in child.GetComponentsInChildren<TriggerPlaceholder>(true)) {
                        var triggerChild = triggerPlaceholder.transform;
                        if (!triggerChild.gameObject.activeSelf) {
                            continue;
                        }
                        var (trigger, configFromTiled) = parseTrigger(triggerChild);
                        // [REMINDER] Same slot-overwrite rule as the trap layer and the pickables above.
                        if ((int)triggerCount < startRdf.Triggers.Count) {
                            startRdf.Triggers[(int)triggerCount] = trigger;
                        } else {
                            startRdf.Triggers.Add(trigger);
                        }
                        result.TriggerConfigFromTileList.Add(configFromTiled);
                        var ud = APP_CalcTriggerUserData(trigger.Id);
                        triggerUdToConfigFromTiled[ud] = configFromTiled;
                        ++triggerCount;
                    }
                    Destroy(child.gameObject); // Delete the whole "ObjectLayer"
                    break;
                default:
                    break;
            }
        }

        startRdf.NpcIdCounter = npcIdCounter;
        startRdf.NpcCount = npcIdCounter - 1;

        startRdf.PickableIdCounter = pickableIdCounter;
        startRdf.PickableCount = pickableIdCounter - 1;

        startRdf.DynamicTrapCount = dynamicTrapCount;
        startRdf.TriggerCount = triggerCount;

        result.SelfParsedRdf = startRdf;
        ensureReflectingPoolStartTrigger(result);

        return result;
    }

    protected virtual TrapConfigFromTiled resolveTrapConfigForRdf(ulong trapUd, Trap tp) {
        if (trapUdToConfigFromTiled.TryGetValue(trapUd, out var existingConfig)) {
            return existingConfig;
        }

        var trapConfigs = PbTrapsOverride.Instance.getUnderlying();
        if (!trapConfigs.TryGetValue(tp.Tpt, out var baseTrapConfig)) {
            throw new KeyNotFoundException($"No TrapConfig for dynamic trap tpt={tp.Tpt}");
        }
        return buildDefaultTrapConfigFromTiled(tp, baseTrapConfig);
    }

    protected static TrapConfigFromTiled buildDefaultTrapConfigFromTiled(Trap tp, TrapConfig baseTrapConfig) {
        var resolved = new TrapConfigFromTiled {
            Id = tp.Id,
            Tpt = tp.Tpt,
            Name = baseTrapConfig.Name,
            BoxHalfSizeX = baseTrapConfig.DefaultBoxHalfSizeX,
            BoxHalfSizeY = baseTrapConfig.DefaultBoxHalfSizeY,
            RenderBoxHalfSizeX = baseTrapConfig.DefaultBoxHalfSizeX,
            RenderBoxHalfSizeY = baseTrapConfig.DefaultBoxHalfSizeY,
            Hp = baseTrapConfig.Hp,
            Destructible = baseTrapConfig.Destructible,
            AllowsRotationFromPhySys = baseTrapConfig.AllowsRotationFromPhySys,
        };
        if (0 < tp.TeamId) {
            resolved.BulletTeamId = tp.TeamId;
        } else if (baseTrapConfig.HasBulletTeamId) {
            resolved.BulletTeamId = baseTrapConfig.BulletTeamId;
        }
        return resolved;
    }

    /// <summary>
    /// Story appends its TRT_REFLECTING_POOL chest to the self-parsed start frame and its TriggerConfigFromTiled at C2.
    /// Arena instead authors two shrines in "JoltOnlinePlayground/map.prefab" near the player birth positions; this
    /// helper injects the Story chest and keeps the arena shrines' open-window timeout on the shared arena knob. Both
    /// modes share the same native Trigger window/choice path.
    /// </summary>
    protected void ensureReflectingPoolStartTrigger(WsReq result) {
        if (null == result || null == result.SelfParsedRdf || null == result.TriggerConfigFromTileList) return;
        bool arena = useArenaReflectingPoolRehearsal;
        // Carried in the existing TriggerConfigFromTiled.RecoveryFrames (native topo sort keeps a positive value).
        // Arena uses the single code-level knob in OnlineArenaBattleConfig for all online Arena battles; Story has its
        // own constant (the paused Story modal does not tick the timeout while open).
        int openTimeoutSeconds = arena
            ? OnlineArenaBattleConfig.ReflectingPoolOpenTimeoutSeconds
            : ReflectingPoolConsts.StoryOpenTimeoutSeconds;
        int openTimeoutFrames = openTimeoutSeconds * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;

        // Authored shrines (the Arena map's two side chests) keep their ids and positions in the map prefab; only the
        // timeout is code-owned so Story and Arena each share one knob across peers.
        int authoredShrineCnt = 0;
        for (int i = 0; i < result.TriggerConfigFromTileList.Count; i++) {
            var authoredCfg = result.TriggerConfigFromTileList[i];
            if (ReflectingPoolConsts.Trt != authoredCfg.Trt) continue;
            authoredCfg.RecoveryFrames = openTimeoutFrames;
            ++authoredShrineCnt;
        }
        if (arena) {
            if (0 == authoredShrineCnt) {
                Debug.LogWarning("[ReflectingPool] arena map has no authored Pattern-F shrine trigger; expected one near each player birth position");
            }
            return;
        }
        if (0 < authoredShrineCnt) return; // the map already provides its own shrine(s); do not stack the C2 chest

        const uint chestTriggerId = 9101;
        for (int i = 0; i < result.TriggerConfigFromTileList.Count; i++) {
            if (result.TriggerConfigFromTileList[i].Id == chestTriggerId) return;
        }
        const float tx = 56.0f;
        const float ty = 2.4f;
        const float halfW = 3.2f;
        const float halfH = 3.0f;
        var cfg = new TriggerConfigFromTiled {
            Id = chestTriggerId,
            Trt = ReflectingPoolConsts.Trt,
            Name = "IndiWavePickableChest1",
            DelayedFrames = 0,
            RecoveryFrames = openTimeoutFrames,
            Quota = 1,
            BulletTeamId = 0,
            BoxHalfSizeX = halfW,
            BoxHalfSizeY = halfH,
            RenderBoxHalfSizeX = 0.75f,
            RenderBoxHalfSizeY = 0.75f,
            ShouldRender = true,
            InitQX = 0f,
            InitQY = 0f,
            InitQZ = 0f,
            InitQW = 1f,
            PublishingToTriggerIdUponExhausted = PbPrimitivesOverride.Instance.getUnderlying().TerminatingTriggerId,
        };
        result.TriggerConfigFromTileList.Add(cfg);
        var trigger = new Trigger {
            Id = chestTriggerId,
            Trt = ReflectingPoolConsts.Trt,
            X = tx,
            Y = ty,
            Z = 0f,
            Quota = 1,
            State = TriggerState.TrReady,
            FramesToRecover = 0,
            FramesInState = 0,
            BulletTeamId = 0,
        };
        var startRdf = result.SelfParsedRdf;
        int existingCount = (int)startRdf.TriggerCount;
        if (existingCount < startRdf.Triggers.Count) {
            startRdf.Triggers[existingCount] = trigger;
        } else {
            startRdf.Triggers.Add(trigger);
        }
        startRdf.TriggerCount = (uint)(existingCount + 1);
        triggerUdToConfigFromTiled[Bindings.APP_CalcTriggerUserData(chestTriggerId)] = cfg;
        Debug.Log($"[ReflectingPool] runtime chest trigger id={chestTriggerId} trt={cfg.Trt} at ({tx:0.0},{ty:0.0}) half=({halfW:0.0}x{halfH:0.0}) openTimeout={openTimeoutSeconds}s ({openTimeoutFrames} rdf)");
    }

    /// <summary>
    /// Unity's ParticleSystem collision module only sees 3D (PhysX) colliders, while the authored
    /// barriers are 2D. Instead of mutating the authored collider object, mirror each flagged
    /// barrier into a dedicated 3D BoxCollider GameObject parented to the MapLayer group at the
    /// same relative transform. Keeps gameplay parsing untouched and makes blockers easy to spot.
    /// </summary>
    protected const float PARTICLE_BLOCKER_DEPTH = 10f;
    protected const string PARTICLE_BLOCKER_SUFFIX = "_ParticleBlocker";

    protected static void EnsureParticleBlockerCollider(in Transform layerRoot, in Transform shapeChild) {
        if (null == layerRoot || null == shapeChild) {
            return;
        }

        var blockerName = shapeChild.name + PARTICLE_BLOCKER_SUFFIX;
        if (null != layerRoot.Find(blockerName)) {
            return; // already mirrored for this barrier
        }

        Vector3 blockerCenter;
        Vector3 blockerSize;

        var boxCollider2D = shapeChild.GetComponent<BoxCollider2D>();
        if (null != boxCollider2D) {
            blockerCenter = new Vector3(boxCollider2D.offset.x, boxCollider2D.offset.y, 0f);
            blockerSize = new Vector3(boxCollider2D.size.x, boxCollider2D.size.y, PARTICLE_BLOCKER_DEPTH);
        } else {
            var polygonCollider2D = shapeChild.GetComponent<PolygonCollider2D>();
            if (null == polygonCollider2D || polygonCollider2D.points.Length == 0) {
                return;
            }
            var points = polygonCollider2D.points;
            float minX = points[0].x, maxX = points[0].x, minY = points[0].y, maxY = points[0].y;
            for (int i = 1; i < points.Length; ++i) {
                var point = points[i];
                if (point.x < minX) minX = point.x;
                if (point.x > maxX) maxX = point.x;
                if (point.y < minY) minY = point.y;
                if (point.y > maxY) maxY = point.y;
            }
            blockerCenter = new Vector3(
                0.5f * (minX + maxX) + polygonCollider2D.offset.x,
                0.5f * (minY + maxY) + polygonCollider2D.offset.y,
                0f);
            blockerSize = new Vector3(maxX - minX, maxY - minY, PARTICLE_BLOCKER_DEPTH);
        }

        var blockerGo = new GameObject(blockerName);
        blockerGo.layer = shapeChild.gameObject.layer;

        var blockerTransform = blockerGo.transform;
        blockerTransform.SetParent(layerRoot, false);
        blockerTransform.localPosition = shapeChild.localPosition;
        blockerTransform.localRotation = shapeChild.localRotation;
        blockerTransform.localScale = shapeChild.localScale;

        var blockerCollider = blockerGo.AddComponent<BoxCollider>();
        blockerCollider.isTrigger = false;
        blockerCollider.center = blockerCenter;
        blockerCollider.size = blockerSize;
    }

    protected float camFovW, camFovH, camPaddingX, camPaddingY;
    protected virtual void calcCameraCaps() {
        effInftyFar = 65535f;
        cameraCapMinX = -effInftyFar;
        cameraCapMaxX = +effInftyFar;
        cameraCapMinY = -effInftyFar;
        cameraCapMaxY = +effInftyFar;
        var grid = underlyingMap.GetComponent<Grid>();
        foreach (Transform child in grid.transform) {
            var mapLayerMeta = child.GetComponent<MapLayer>();
            if (null == mapLayerMeta) continue;
            switch (mapLayerMeta.primaryLayerType) {
                case MapLayerType.GrandCameraBound: {
                        var boxCollider2D = child.GetComponent<BoxCollider2D>();

                        // This layer can be absent.
                        var (candidateCamMinWx, candidateCamMinWy) = (boxCollider2D.bounds.min.x, boxCollider2D.bounds.min.y);
                        var (candidateCamMaxWx, candidateCamMaxWy) = (boxCollider2D.bounds.max.x, boxCollider2D.bounds.max.y);

                        // [WARNING] The inequality checks below are NOT typos! They're meant to shrink the default camera range! 
                        if (candidateCamMinWx > cameraCapMinX) {
                            cameraCapMinX = candidateCamMinWx;
                        }
                        if (candidateCamMaxWx < cameraCapMaxX) {
                            cameraCapMaxX = candidateCamMaxWx;
                        }
                        if (candidateCamMinWy > cameraCapMinY) {
                            cameraCapMinY = candidateCamMinWy;
                        }
                        if (candidateCamMaxWy < cameraCapMaxY) {
                            cameraCapMaxY = candidateCamMaxWy;
                        }
                    }
                    Destroy(child.gameObject); // Delete the whole "ObjectLayer"
                    break;
            }
        }

        // Now pad the camera caps.
        camFovW = (2.0f * gameplayCamera.orthographicSize * gameplayCamera.aspect);
        camFovH = (2.0f * gameplayCamera.orthographicSize);
        camPaddingX = (camFovW * .5f);
        camPaddingY = (camFovH * .5f);
        cameraCapMinX += camPaddingX;
        cameraCapMaxX -= camPaddingX;
        cameraCapMinY += camPaddingY;
        cameraCapMaxY -= camPaddingY;

        grandCameraCapMinX = cameraCapMinX;
        grandCameraCapMaxX = cameraCapMaxX;
        grandCameraCapMinY = cameraCapMinY;
        grandCameraCapMaxY = cameraCapMaxY;

        npcInterpolationDis2Threshold = (effInftyFar * 0.125f) * (effInftyFar * 0.125f);
        playerAnimPool.SetGeometricConsts(effInftyFar, characterZ);
        npcAnimPool.SetGeometricConsts(effInftyFar, characterZ);
        bulletAnimPool.SetGeometricConsts(effInftyFar, bulletZ);
        trapAnimPool.SetGeometricConsts(effInftyFar, trapZ);
        triggerAnimPool.SetGeometricConsts(effInftyFar, triggerZ);
        inplaceHpBarAnimPool.SetGeometricConsts(effInftyFar, inplaceHpBarZ);
        pickableAnimPool.SetGeometricConsts(effInftyFar, pickableZ);
        gameplayBtnsHintAnimPool.SetGeometricConsts(effInftyFar, bulletZ);
        sfxSourceAnimPool.SetGeometricConsts(effInftyFar, characterZ);
        aimingRayAnimPool.SetGeometricConsts(effInftyFar, bulletZ);
        if (debugDrawingEnabled && null != debugColliderPrefab) {
            lazyInitDebugColliderAnimPool(-1);
        }
        selfBattleHeading.ResetSelf();
    }

    protected virtual void parseCharacterDownsync(Transform ts, uint speciesId, CharacterOptions characterOptions, ref CharacterDownsync chd) {
        var chConfig = characters[speciesId];
        chd.X = ts.position.x;
        chd.Y = ts.position.y;
        chd.Speed = chConfig.Speed;
        chd.RemainingAirJumpQuota = PbBuilders.AirJumpQuotaCap(chConfig, chd.SkillTreeState);
        chd.RemainingAirDashQuota = PbBuilders.AirDashQuotaCap(chConfig, chd.SkillTreeState);
        chd.ChState = CharacterState.InAirIdle1NoJump;
        chd.FramesToRecover = 0;
        chd.QX = ts.rotation.x;
        chd.QY = ts.rotation.y;
        chd.QZ = ts.rotation.z;
        chd.QW = ts.rotation.w;
        chd.AimingQX = 0;
        chd.AimingQY = 0;
        chd.AimingQZ = 0;
        chd.AimingQW = 1;
        chd.VelX = 0;
        chd.VelY = 0;
        chd.BulletTeamId = characterOptions.teamId;
        chd.Hp = chConfig.Hp;
        chd.Mp = chConfig.Mp;
        chd.SpeciesId = chConfig.SpeciesId;
    }

    protected virtual (Trap, TrapConfigFromTiled) parseTrap(Transform child) {

        TrapPlaceholder trapPlaceholder = child.GetComponent<TrapPlaceholder>();
        uint trapId = trapPlaceholder.id;
        uint tptVal = trapPlaceholder.tpt;

        if (PbPrimitivesOverride.TPT_NONE == tptVal) {
            throw new ArgumentNullException($"Property tpt MUST be set for ts in TrapStartingPos for trapId={trapId}");
        }

        TrapConfigFromTiled trapConfigFromTiled = trapPlaceholder.buildTrapConfigFromTiled();

        Trap trap = new Trap {
            Id = trapId,
            Tpt = tptVal,
            X = trapConfigFromTiled.InitX,
            Y = trapConfigFromTiled.InitY,
            Z = trapConfigFromTiled.InitZ,
            QX = trapConfigFromTiled.InitQX,
            QY = trapConfigFromTiled.InitQY,
            QZ = trapConfigFromTiled.InitQZ,
            QW = trapConfigFromTiled.InitQW,
        };
        if (trapConfigFromTiled.HasBulletTeamId) {
            trap.TeamId = trapConfigFromTiled.BulletTeamId;
        }

        return (trap, trapConfigFromTiled);
    }

    protected virtual (Trigger, TriggerConfigFromTiled) parseTrigger(Transform child) {
        TriggerPlaceholder triggerPlaceholder = child.GetComponent<TriggerPlaceholder>();

        uint triggerId = triggerPlaceholder.id;
        uint trtVal = triggerPlaceholder.trt;

        if (PbPrimitivesOverride.TRT_NONE == trtVal) {
            throw new ArgumentNullException($"Property trt MUST be set for ts in TrapStartingPos for triggerId={triggerId}");
        }

        TriggerConfigFromTiled triggerConfigFromTiled = triggerPlaceholder.buildTriggerConfigFromTiled();

        Trigger trigger = new Trigger {
            Id = triggerId,
            Trt = trtVal,
            X = child.position.x,
            Y = child.position.y,
            Z = child.position.z,
        };

        return (trigger, triggerConfigFromTiled);
    }

    protected Vector3 newPosHolder = new Vector3();
    protected Vector3 newTlPosHolder = new Vector3(), newTrPosHolder = new Vector3(), newBlPosHolder = new Vector3(), newBrPosHolder = new Vector3();
    protected Vector3 pointInCamViewPortHolder = new Vector3();
    protected Vector2 camDiffDstHolder = new Vector2();

    protected virtual void clampToMapBoundary(ref Vector3 posHolder, in float dt) {
        float newX = posHolder.x, newY = posHolder.y, newZ = posHolder.z;
        if (newX > grandCameraCapMaxX) {
            newX = grandCameraCapMaxX;
        }
        if (newX < grandCameraCapMinX) {
            newX = grandCameraCapMinX;
        }
        if (newY > grandCameraCapMaxY) {
            newY = grandCameraCapMaxY;
        }
        if (newY < grandCameraCapMinY) {
            newY = grandCameraCapMinY;
        }

        posHolder.Set(newX, newY, newZ);
    }

    protected float SQUARED_DISTANCE_NO_MOVE_THRESHOLD = 0.02125f / DEFAULT_PIXELS_PER_UNIT;
    protected float CROUCH_PEEKING_CAM_SPEED_FACTOR = 1.5f;
    protected float camCurrSpeedPerSecond = 0.0f;
    protected float CAM_SPEED_LINEAR_DAMPING = 0.2f;
    protected float CAM_REGULAR_ACC_PER_SECOND = 6.5f;
    protected float CAM_FAST_ACC_PER_SECOND = 8.0f;

    // [REMINDER] Expressed per second, and consumed the same way as "CAM_SPEED_BOUNDARY_CLAMPING" -- the lerping
    // factor of a frame is "CAM_ORTHOSIZE_LERP_SPEED_PER_SECOND * Time.deltaTime".
    protected const float CAM_ORTHOSIZE_LERP_SPEED_PER_SECOND = 0.1f;

    /// <summary>
    /// Exponential settle rate for "syncGameplayCamOrthosize", in 1/seconds. ~95% of a zoom change lands in
    /// "3/k" = 0.1875s at k=16 (raised from 8 = 0.375s on feel: a per-room "newOrthoSize" zoom read as sluggish).
    /// </summary>
    protected const float CAM_ORTHOSIZE_SETTLE_RATE_PER_SECOND = 16.0f;

    /// <summary>
    /// Keeps the gameplay camera's zoom chasing "targetCamOrthosize". The target is latched from the first
    /// detected "gameplayCamera.orthographicSize", so a map that never assigns it keeps its authored zoom,
    /// while assigning it (e.g. from a cutscene) zooms smoothly instead of snapping.
    /// </summary>
    protected virtual void syncGameplayCamOrthosize(in float dt) {
        if (null == gameplayCamera) return;

        float currOrthosize = gameplayCamera.orthographicSize;
        if (!camOrthosizeInitialized) {
            targetCamOrthosize = currOrthosize; // First detection
            camOrthosizeInitialized = true;
            return;
        }

        if (Mathf.Approximately(currOrthosize, targetCamOrthosize)) {
            // Snap away the residual of the asymptotic lerp so that the two actually settle on one value,
            // which keeps the derived values (e.g. "camFovW"/"camPaddingX") stable for the frame.
            gameplayCamera.orthographicSize = targetCamOrthosize;
            return;
        }

        // [REMINDER] Frame-rate independent settle. "1 - exp(-k*dt)" reaches ~95% of the way in "3/k" seconds,
        // so k=16 settles in ~0.19s. The previous "k*dt" form was a per-frame lerp factor: at 60fps that is
        // 0.1*0.0167 = 0.17% per frame, i.e. a time constant near 10 SECONDS, which reads as "the zoom never moves".
        float orthosizeAlpha = 1.0f - Mathf.Exp(-CAM_ORTHOSIZE_SETTLE_RATE_PER_SECOND * dt);
        gameplayCamera.orthographicSize = Mathf.Lerp(currOrthosize, targetCamOrthosize, orthosizeAlpha);
    }

    protected virtual void shakeCameraIfApplicable(ref Vector3 posHolder) {
        if (!shouldShakeCamera) {
            return;
        }

        // Only the local player's hit stun should shake the gameplay camera.
        if (0 == hitSelfStunShakeFramesRemaining) {
            hitSelfStunShakeSeed = UnityEngine.Random.Range(0.0f, 1000.0f);
        }

        hitSelfStunShakeFramesRemaining = Mathf.Max(
            hitSelfStunShakeFramesRemaining,
            hitSelfStunShakeDurationFrames);

        if (null != gameplayCamera) {
            float progress = (float)hitSelfStunShakeFramesRemaining / Mathf.Max(1, hitSelfStunShakeDurationFrames);
            float noiseTime = hitSelfStunShakeSeed + Time.time * hitSelfStunShakeFrequency;
            float shakeX = Mathf.PerlinNoise(noiseTime, 0.0f) * 2.0f - 1.0f;
            float shakeY = Mathf.PerlinNoise(0.0f, noiseTime) * 2.0f - 1.0f;

            posHolder += new Vector3(
                shakeX * hitSelfStunShakeAmplitude * progress,
                shakeY * hitSelfStunShakeAmplitude * progress,
                0.0f);
        }

        --hitSelfStunShakeFramesRemaining;
    }

    /// <summary>
    /// Per-character state for the damage-event/hitstop gate: previous HP, previous "DamagedHintRdfCountdown" and
    /// the last render-frame id that emitted a hitstop. Rollback re-applies replay frames, so the tracker drops the
    /// same (or an older) event id while letting a strictly newer one through; the guard mirrors the anim controllers'
    /// "currRdfId &lt;= GetLastActiveRdfId()" check. The classification and dedupe rules live in "HitStopRules" so
    /// EditMode tests can cover them without a scene.
    /// </summary>
    private readonly HitStopTracker hitStopTracker = new HitStopTracker();

    /// <summary>
    /// Whether hitstop is allowed in this mode. Online controllers override this to false: freezing the camera is a
    /// single-player feel device, and in rollback it invites duplicated/backwards-triggered freezes.
    /// </summary>
    protected virtual bool supportsHitStop {
        get { return true; }
    }
    protected float hitStopSecondsRemaining = 0.0f;
    private JoltCharacterAnimController hitStopPausedCtrl = null;
    private JoltCharacterAnimController hitStopPausedAttackerCtrl = null;

    /// <summary>
    /// Baseline hitstop duration, kept for callers that do not know hit severity. Damage events use the ladder
    /// in "HitStopRules": light 35 ms, medium 55 ms, heavy 80 ms, kill 110 ms, boss kill 160 ms. The light end
    /// stays under two frames at 60 fps so rapid string hits do not turn into stutter; the kill beat is long
    /// enough to read with the eyes closed.
    /// </summary>
    public const float HIT_STOP_SECONDS = HitStopRules.BaselineHitStopSeconds;

    /// <summary>Last hitstop that was actually requested, for the live feel probe.</summary>
    public float LastHitStopSeconds { get; private set; }
    public string LastHitStopKind { get; private set; } = "";
    /// <summary>Last killing-blow hitstop, kept apart from the newest event because a counter-hit can follow it.</summary>
    public float LastKillHitStopSeconds { get; private set; }
    public string LastKillHitStopKind { get; private set; } = "";
    /// <summary>Number of hitstops requested by damage events (offline feel probe).</summary>
    public int HitStopRequestCount { get { return hitStopTracker.RequestCount; } }
    /// <summary>Number of rollback re-applies that would have requested a hitstop again and were deduped.</summary>
    public int HitStopDuplicateSuppressedCount { get { return hitStopTracker.DuplicateSuppressedCount; } }
    /// <summary>Bounded history of hitstops requested by damage events, oldest first.</summary>
    public IReadOnlyList<HitStopHistoryEntry> HitStopHistory { get { return hitStopTracker.History; } }

    /// <summary>
    /// Requests a hitstop. Camera position is held and the damaged character's animation is paused for the
    /// duration; the attacker's animation is paused as well when it is a different character (the player on an
    /// NPC hit). Nothing about the sim (positions, HP, RDF stepping) is touched.
    /// </summary>
    public void requestHitStop(float seconds, JoltCharacterAnimController chAnimCtrl, JoltCharacterAnimController attackerAnimCtrl = null, string kind = "") {
        if (seconds <= 0.0f) return;
        hitStopSecondsRemaining = Mathf.Max(hitStopSecondsRemaining, seconds);
        LastHitStopSeconds = seconds;
        LastHitStopKind = kind;
        if (null != hitStopPausedCtrl && hitStopPausedCtrl != chAnimCtrl) {
            hitStopPausedCtrl.pause(false);
        }
        hitStopPausedCtrl = chAnimCtrl;
        if (null != chAnimCtrl) {
            chAnimCtrl.pause(true);
        }
        if (null != hitStopPausedAttackerCtrl && hitStopPausedAttackerCtrl != attackerAnimCtrl && hitStopPausedAttackerCtrl != chAnimCtrl) {
            hitStopPausedAttackerCtrl.pause(false);
        }
        hitStopPausedAttackerCtrl = (null != attackerAnimCtrl && attackerAnimCtrl != chAnimCtrl) ? attackerAnimCtrl : null;
        if (null != hitStopPausedAttackerCtrl) {
            hitStopPausedAttackerCtrl.pause(true);
        }
    }

    /// <summary>Advances the hitstop timer; returns true while it is active (callers should skip camera work).</summary>
    protected bool tickHitStop() {
        if (0.0f >= hitStopSecondsRemaining) return false;
        hitStopSecondsRemaining -= Time.deltaTime;
        if (0.0f >= hitStopSecondsRemaining) {
            hitStopSecondsRemaining = 0.0f;
            if (null != hitStopPausedCtrl) {
                hitStopPausedCtrl.pause(false);
                hitStopPausedCtrl = null;
            }
            if (null != hitStopPausedAttackerCtrl) {
                hitStopPausedAttackerCtrl.pause(false);
                hitStopPausedAttackerCtrl = null;
            }
            return false;
        }
        return true;
    }

    // M2-4 live probes. "lastChStateByKey" is updated once per applyRdf pass for every player/NPC, so entering or
    // leaving BlownUp1 is seen even on frames with no new damage event. "firstHitProbedKeys" records the first HP
    // drop of each live NPC; the state/time classification itself lives in "HitStopProbeRules".
    private struct BlownUpEnterInfo {
        public int RdfId;
        public int FramesInState;
    }
    private readonly Dictionary<ulong, CharacterState> lastChStateByKey = new Dictionary<ulong, CharacterState>();
    private readonly Dictionary<ulong, BlownUpEnterInfo> blownUpEnterByKey = new Dictionary<ulong, BlownUpEnterInfo>();
    private readonly HashSet<ulong> firstHitProbedKeys = new HashSet<ulong>();

    public int BlownUpEnterCount { get; private set; }
    public int BlownUpExitCount { get; private set; }
    /// <summary>RdfId of the most recent BlownUp1 enter or leave transition.</summary>
    public int LastBlownUpRdfId { get; private set; }
    public int LastBlownUpEnterRdfId { get; private set; }
    public ulong LastBlownUpLookupKey { get; private set; }
    public uint LastBlownUpSpeciesId { get; private set; }
    public int LastBlownUpFramesInStateOnEnter { get; private set; }
    /// <summary>RDF step span from the BlownUp1 enter frame to the first non-BlownUp1 frame (set on leave).</summary>
    public int LastBlownUpDurationFrames { get; private set; }

    public int FirstHitProbeCount { get; private set; }
    public int LastFirstHitRdfId { get; private set; }
    public ulong LastFirstHitLookupKey { get; private set; }
    public uint LastFirstHitSpeciesId { get; private set; }
    public int LastFirstHitDamage { get; private set; }
    public CharacterState LastFirstHitState { get; private set; } = CharacterState.InvalidChState;
    public string LastFirstHitStateName { get { return LastFirstHitState.ToString(); } }
    public bool LastFirstHitFlinched { get; private set; }
    public bool LastFirstHitIsBoss { get; private set; }

    private void observeBlownUpProbe(int rdfId, CharacterDownsync chd, ulong lookupKey) {
        CharacterState previousState;
        bool hadPreviousState = lastChStateByKey.TryGetValue(lookupKey, out previousState);
        BlownUpTransition transition = HitStopProbeRules.ClassifyBlownUpTransition((int)previousState, (int)chd.ChState, hadPreviousState);
        lastChStateByKey[lookupKey] = chd.ChState;

        if (BlownUpTransition.Enter == transition) {
            blownUpEnterByKey[lookupKey] = new BlownUpEnterInfo { RdfId = rdfId, FramesInState = chd.FramesInChState };
            ++BlownUpEnterCount;
            LastBlownUpRdfId = rdfId;
            LastBlownUpEnterRdfId = rdfId;
            LastBlownUpLookupKey = lookupKey;
            LastBlownUpSpeciesId = chd.SpeciesId;
            LastBlownUpFramesInStateOnEnter = chd.FramesInChState;
            LastBlownUpDurationFrames = 0;
            Debug.Log($"[BlownUpProbe] enter rdfId={rdfId} lookupKey={lookupKey} speciesId={chd.SpeciesId} hp={chd.Hp} framesInChState={chd.FramesInChState}");
        } else if (BlownUpTransition.Exit == transition) {
            BlownUpEnterInfo enterInfo;
            int enterRdfId = 0;
            int enterFramesInState = 0;
            int durationFrames = 0;
            if (blownUpEnterByKey.TryGetValue(lookupKey, out enterInfo)) {
                enterRdfId = enterInfo.RdfId;
                enterFramesInState = enterInfo.FramesInState;
                durationFrames = Math.Max(0, rdfId - enterRdfId);
                blownUpEnterByKey.Remove(lookupKey);
            }
            ++BlownUpExitCount;
            LastBlownUpRdfId = rdfId;
            LastBlownUpLookupKey = lookupKey;
            LastBlownUpSpeciesId = chd.SpeciesId;
            LastBlownUpFramesInStateOnEnter = enterFramesInState;
            LastBlownUpDurationFrames = durationFrames;
            Debug.Log($"[BlownUpProbe] leave rdfId={rdfId} lookupKey={lookupKey} speciesId={chd.SpeciesId} hp={chd.Hp} framesInChState={chd.FramesInChState} enterRdfId={enterRdfId} durationFrames={durationFrames} enterFramesInState={enterFramesInState}");
        }
    }

    private void observeFirstHitProbe(int rdfId, CharacterDownsync chd, ulong lookupKey, bool isNpc, bool isActiveBoss, in HitStopDecision hitStopDecision) {
        if (!HitStopProbeRules.ShouldRecordFirstHit(isNpc, firstHitProbedKeys.Contains(lookupKey), hitStopDecision.HadPreviousHp, hitStopDecision.PreviousHp, chd.Hp)) {
            return;
        }
        firstHitProbedKeys.Add(lookupKey);
        bool flinched = HitStopProbeRules.IsFlinchState((int)chd.ChState);
        ++FirstHitProbeCount;
        LastFirstHitRdfId = rdfId;
        LastFirstHitLookupKey = lookupKey;
        LastFirstHitSpeciesId = chd.SpeciesId;
        LastFirstHitDamage = hitStopDecision.Damage;
        LastFirstHitState = chd.ChState;
        LastFirstHitFlinched = flinched;
        LastFirstHitIsBoss = isActiveBoss;
        Debug.Log($"[FirstHitProbe] rdfId={rdfId} lookupKey={lookupKey} speciesId={chd.SpeciesId} hp={chd.Hp} prevHp={hitStopDecision.PreviousHp} damage={hitStopDecision.Damage} state={chd.ChState} flinched={flinched} isBoss={isActiveBoss}");
    }

    protected virtual void cameraTrack(RenderFrame rdf, RenderFrame prevRdf) {
        if (tickHitStop()) return;
        float dt = Time.deltaTime;
        // [NOTE] Kept ahead of the "forceCameraTeleport"/"null == rdf" early returns on purpose: the zoom must
        // keep settling even on the frames where the camera itself is pinned or the frame has been torn down.
        syncGameplayCamOrthosize(dt);
        uint targetJoinIndex = selfJoinIndex; // TODO
        ulong playerUd = APP_CalcPlayerUserData(targetJoinIndex);
        int joinIndexArrIdx = (int)targetJoinIndex - 1;
        // [NOTE] "Players" is empty whenever the battle has been torn down ("onBattleStopped" -> "PreemptRenderFrameBeforeMerge"),
        // and LateUpdate keeps calling this every frame in that window, so index only after a bounds check.
        if (null == rdf || 0 > joinIndexArrIdx || joinIndexArrIdx >= rdf.Players.Count) return;
        var playerChd = rdf.Players[joinIndexArrIdx];
        var chd = playerChd.Chd;
        var chConfig = characters[chd.SpeciesId];
        var (chGameObj, oldUd) = playerAnimPool.GetOrCreateAnimNode(playerUd, chd.SpeciesId, chConfig, underlyingMap.transform);

        if (forceCameraTeleport) {
            var (wx, wy) = (chd.X, chd.Y);
            newPosHolder.Set(wx, wy, chGameObj.transform.position.z);
            chGameObj.transform.position = newPosHolder;

            newPosHolder.Set(wx, wy, defaultGameplayCamZ);
            clampToMapBoundary(ref newPosHolder, dt);
            gameplayCamera.transform.position = newPosHolder;
            forceCameraTeleport = false;
            return;
        }

        bool isCrouching = (
                             CharacterState.CrouchIdle1 == chd.ChState
                           || CharacterState.CrouchAtk1 == chd.ChState
                           || CharacterState.CrouchAtked1 == chd.ChState
                            );

        bool isProactivelyJumping = (
                             CharacterState.InAirIdle1ByJump == chd.ChState
                           || CharacterState.InAirIdle2ByJump == chd.ChState
                           || CharacterState.InAirIdle1BySlipJump == chd.ChState
                           || CharacterState.InAirIdle1ByWallJump == chd.ChState
                            );
        float camMaxSpeedPerSecond = chd.Speed;
        float camEffAccPerSecond = CAM_REGULAR_ACC_PER_SECOND;
        bool isChdMoving = (PbPrimitivesOverride.Instance.getUnderlying().LengthEps < Mathf.Abs(chd.VelX - chd.GroundVelX) || PbPrimitivesOverride.Instance.getUnderlying().LengthEps < Mathf.Abs(chd.VelY - chd.GroundVelY));

        var camOldPos = gameplayCamera.transform.position;
        newPosHolder.Set(chGameObj.transform.position.x, chGameObj.transform.position.y, defaultGameplayCamZ);

        var (offCameraCenterRadioSquaredX, offCameraCenterRadioSquaredY) = calcOffCameraCenterRatioSquared(newPosHolder);
        bool justDead = ((0 >= chd.Hp) || (0 < chd.NewBirthRdfCountdown));
        if (justDead || battleResultIsSet) {
            newPosHolder.Set(chGameObj.transform.position.x, chGameObj.transform.position.y, defaultGameplayCamZ);
            camEffAccPerSecond = CAM_FAST_ACC_PER_SECOND;
            camCurrSpeedPerSecond = Mathf.Lerp(camCurrSpeedPerSecond, camMaxSpeedPerSecond, camEffAccPerSecond * dt);
        } else {
            if (offCameraCenterRadioSquaredX > SQUARED_DISTANCE_NO_MOVE_THRESHOLD || offCameraCenterRadioSquaredY > SQUARED_DISTANCE_NO_MOVE_THRESHOLD) {
                newPosHolder.Set(chGameObj.transform.position.x, chGameObj.transform.position.y, defaultGameplayCamZ);
                if (isChdMoving) {
                    float offCamTrackingBoost = 5f * (offCameraCenterRadioSquaredX + offCameraCenterRadioSquaredY - SQUARED_DISTANCE_NO_MOVE_THRESHOLD);
                    float verticalTrackingBoost = 0.1f * (Math.Abs(chd.VelY) / chConfig.Speed);
                    camMaxSpeedPerSecond *= (1f + offCamTrackingBoost + verticalTrackingBoost);
                } else if (isCrouching) {
                    camMaxSpeedPerSecond = CROUCH_PEEKING_CAM_SPEED_FACTOR * chd.Speed;
                }
                camCurrSpeedPerSecond = Mathf.Lerp(camCurrSpeedPerSecond, camMaxSpeedPerSecond, camEffAccPerSecond * dt);

                // [REMINDER] Regularly looking a bit upward.
                newPosHolder.y = (chGameObj.transform.position.y + chConfig.CapsuleHalfHeight * 1.5f);
            } else {
                newPosHolder.Set(camOldPos.x, camOldPos.y, defaultGameplayCamZ);
                camCurrSpeedPerSecond = camCurrSpeedPerSecond * Math.Max(0.0f, 1.0f - CAM_SPEED_LINEAR_DAMPING);
                if (isCrouching) {
                    camMaxSpeedPerSecond = CROUCH_PEEKING_CAM_SPEED_FACTOR * chd.Speed;
                    camCurrSpeedPerSecond = Mathf.Lerp(camCurrSpeedPerSecond, camMaxSpeedPerSecond, camEffAccPerSecond * dt);
                }
            }

            // [REMINDER] When crouching or jumping, fine tune camera position.
            if (isCrouching) {
                newPosHolder.y = (chGameObj.transform.position.y - chConfig.CapsuleHalfHeight * 3.5f);
            } else if (isProactivelyJumping) {
                newPosHolder.y = (chGameObj.transform.position.y + chConfig.CapsuleHalfHeight * 3.0f);
            }
        }

        camCurrSpeedPerSecond = Math.Max(0.1f * camMaxSpeedPerSecond, camCurrSpeedPerSecond); // Don't be too small such that "stepLength" becomes essentially 0
        camDiffDstHolder.Set(newPosHolder.x - camOldPos.x, newPosHolder.y - camOldPos.y);
        float camDiffMagnitude = camDiffDstHolder.magnitude;
        var stepLength = camCurrSpeedPerSecond * dt;
        if (stepLength > camDiffMagnitude) {
            // Immediately teleport
        } else {
            var newMapPosDiff2 = camDiffDstHolder.normalized * stepLength;
            newPosHolder.Set(camOldPos.x + newMapPosDiff2.x, camOldPos.y + newMapPosDiff2.y, defaultGameplayCamZ);
        }
        shakeCameraIfApplicable(ref newPosHolder);
        clampToMapBoundary(ref newPosHolder, dt);

        gameplayCamera.transform.position = newPosHolder;
    }

    protected void assignShouldShakeCameraIfApplicable(in PlayerCharacterDownsync playerChd) {
        var chd = playerChd.Chd;
        if ((CharacterState.Dying == chd.ChState || CharacterState.BlownUp1 == chd.ChState || CharacterState.Def1Broken == chd.ChState) && chd.FramesInChState < hitSelfStunShakeDurationFrames) {
            if (playerChd.JoinIndex == selfJoinIndex) {
                shouldShakeCamera = true;
            } else if (chd.LastDamagedByUd == GetSelfUd()) {
                shouldShakeCamera = true;
            }
        } else if (0 < chd.HitSelfStunFrames) {
            if (playerChd.JoinIndex == selfJoinIndex) {
                shouldShakeCamera = true;
            }
        }
    }

    protected void assignShouldShakeCameraIfApplicable(in NpcCharacterDownsync npcChd) {
        var chd = npcChd.Chd;
        if ((CharacterState.BlownUp1 == chd.ChState || CharacterState.Def1Broken == chd.ChState) && chd.FramesInChState < hitSelfStunShakeDurationFrames) {
            if (chd.LastDamagedByUd == GetSelfUd()) {
                shouldShakeCamera = true;
            }
        }
    }

    protected virtual float calcOnMapSfxAttenuation(in float wx, in float wy, in float anchorWx, in float anchorWy) {
        float dx = (wx - anchorWx), dy = (wy - anchorWy);
        float dis2 = dx * dx + dy * dy;
        float distanceAttenuation = (dis2 < SFX_ATTENUATION_REFERENCE_DISTANCE2) ? 0 : 0.1f * (SFX_ATTENUATION_REFERENCE_DISTANCE2 / dis2);
        return distanceAttenuation;
    }

    /*
    The self player's slot configs are invariant between claim changes, so they are resolved once and cached instead of
    being asked of the engine every render frame ("applyRdf" runs per frame; the claim only moves on a level-up or a
    gear swap). Species and claim state are both part of the key because a new level can change either.
    */
    private uint cachedSlotSpeciesId = PbPrimitivesOverride.SPECIES_NONE_CH;
    private ulong cachedSlotSkillTreeState = ulong.MaxValue;
    private InventorySlotConfig cachedAtk1Magazine;
    private InventorySlotConfig cachedSuperAtkGauge;

    private void resolveSelfSlotConfigs(in CharacterConfig chConfig, ulong skillTreeState) {
        if (cachedSlotSpeciesId == chConfig.SpeciesId && cachedSlotSkillTreeState == skillTreeState) return;
        cachedSlotSpeciesId = chConfig.SpeciesId;
        cachedSlotSkillTreeState = skillTreeState;
        cachedAtk1Magazine = PbBuilders.ResolveAtk1Magazine(chConfig, skillTreeState);
        cachedSuperAtkGauge = PbBuilders.ResolveSuperAtkGauge(chConfig, skillTreeState);
    }

    protected virtual void applyRdf(RenderFrame rdf, StepResult? stepResult, float dtSeconds) {
        int rdfId = rdf.Id;
        AimTrace.OnRdf(rdfId, rdf, stepResultHolder);
        hideParalyzeVfxForNextRdf();
        float selfPlayerWx = 0f, selfPlayerWy = 0f;
        activeChdDictionary.Clear();
        activeTriggerDictionary.Clear();
        shouldShakeCamera = false;
        JoltCharacterAnimController selfAnimCtrl = null;
        for (int k = 0; k < roomCapacity; k++) {
            var player = rdf.Players[k];
            ulong playerUd = Bindings.APP_CalcPlayerUserData(player.JoinIndex);
            var currCharacterDownsync = player.Chd;
            var chConfig = characters[currCharacterDownsync.SpeciesId];
            activeChdDictionary.Add(playerUd, currCharacterDownsync);
            observeBlownUpProbe(rdfId, currCharacterDownsync, playerUd);

            var (wx, wy) = (currCharacterDownsync.X, currCharacterDownsync.Y);

            if (player.JoinIndex == selfJoinIndex) {
                selfPlayerWx = wx;
                selfPlayerWy = wy;
                selfBattleHeading.SetCharacter(player, currCharacterDownsync);
                resolveSelfSlotConfigs(chConfig, currCharacterDownsync.SkillTreeState);
                var resolvedAtk1Magazine = cachedAtk1Magazine;
                if (null != resolvedAtk1Magazine) {
                    var slotData = currCharacterDownsync.Atk1Magazine;
                    if (null != slotData && InventorySlotStockType.NoneIv != slotData.StockType) {
                        var ivSlotGui = iptmgr.btnB.GetComponent<InventorySlotBadge>();
                        ivSlotGui.updateData(slotData, resolvedAtk1Magazine);
                        iptmgr.btnB.gameObject.SetActive(true);
                    } else {
                        iptmgr.btnB.gameObject.SetActive(false);
                    }
                }

                var battleSpecificConfig = cachedWsReqForStartRdf.BattleSpecificConfig;
                var characterOverrides = (null == battleSpecificConfig ? null : battleSpecificConfig.CharacterOverrides);
                var chOverride = ((null == characterOverrides || !characterOverrides.ContainsKey(playerUd)) ? null : characterOverrides[playerUd]);

                /*
                [BladeGirl] The super attack gauge owns "BtnC" -- that is the button bound to "pattern_inventory_slot_c", i.e. the one that
                fires a character's super attack ("BladeGirlGroundSlash4" for BladeGirl, "Wolverine1Summon1" for Wolverine1), and "BtnC" is
                the only badge in "VirtualJoystick.prefab" whose "Gauge"/"GaugeForeground"/"PositiveGaugeInterpolator" ring is wired.
                Hence inventory slot 0 moved to "BtnD" below.

                [WARNING] "BadgeName" must be non-empty, otherwise "InventorySlotBadge.updateData" would request the Addressables address
                "IvBadges/" and fail -- "BOUNTYHUNTER" still carries a "SuperAtkGauge" config without one, so its gauge stays
                hidden until it gets a badge icon. "GaugeRequired == 0" must be rejected too, it is the divisor of the ring fill.
                ("RED_RIDINGHOOD" had the same dead config but it is cleared in "PbCharactersOverride", hence "superAtkGaugeData" is null.)
                */
                var superAtkGaugeConfig = cachedSuperAtkGauge;
                var superAtkGaugeData = currCharacterDownsync.SuperAtkGauge;
                bool hasSuperAtkGauge = (null != superAtkGaugeConfig
                    && null != superAtkGaugeData
                    && InventorySlotStockType.NoneIv != superAtkGaugeData.StockType
                    && !string.IsNullOrEmpty(superAtkGaugeConfig.BadgeName)
                    && 0 < superAtkGaugeConfig.GaugeRequired);
                if (hasSuperAtkGauge) {
                    var superAtkGaugeGui = iptmgr.btnC.GetComponent<InventorySlotBadge>();
                    superAtkGaugeGui.updateData(superAtkGaugeData, superAtkGaugeConfig);
                    iptmgr.btnC.gameObject.SetActive(true);
                } else {
                    iptmgr.btnC.gameObject.SetActive(false);
                }

                int effSlotsCountLimit = (currCharacterDownsync.InventorySlots.Count < chConfig.InitInventorySlots.Count ? currCharacterDownsync.InventorySlots.Count : chConfig.InitInventorySlots.Count);
                int effInventoryCount = 0;

                for (int i = 0; i < effSlotsCountLimit; i++) {
                    var slotData = currCharacterDownsync.InventorySlots[i];
                    InventorySlotConfig slotConfig = chConfig.InitInventorySlots[i];
                    if (null != chOverride && null != chOverride.InitInventorySlots && i < chOverride.InitInventorySlots.Count) {
                        slotConfig = chOverride.InitInventorySlots[i];
                    }
                    if (InventorySlotStockType.NoneIv == slotData.StockType) continue; // [WARNING] An empty slot keeps its fixed index for the whole battle, hence "continue" instead of "break".
                    if (0 == slotData.Quota && PbPrimitivesOverride.Instance.getUnderlying().NoSkill == slotData.AdhocSkillId) continue;
                    // [WARNING] "BtnC" belongs to the super attack gauge now, hence slot 0 starts at "BtnD". "BtnF" is NOT assigned in
                    // "VirtualJoystick.prefab" yet, so a second inventory slot is simply not rendered until it is.
                    var targetBtn = (0 == i ? iptmgr.btnD : iptmgr.btnF);
                    if (null == targetBtn) continue;
                    targetBtn.gameObject.SetActive(true);
                    var ivSlotGui = targetBtn.GetComponent<InventorySlotBadge>();
                    ivSlotGui.updateData(slotData, slotConfig);
                    ++effInventoryCount;
                }

                // Only the inventory-slot widgets are cleared here; "BtnC" is owned by the super attack gauge branch above.
                if (0 >= effInventoryCount) {
                    if (null != iptmgr.btnD) iptmgr.btnD.gameObject.SetActive(false);
                    if (null != iptmgr.btnF) iptmgr.btnF.gameObject.SetActive(false);
                }
            }

            assignShouldShakeCameraIfApplicable(in player);

            var (chAnimCtrlRaw, oldUd) = playerAnimPool.GetOrCreateAnimNode(playerUd, currCharacterDownsync.SpeciesId, chConfig, underlyingMap.transform);
            var chAnimCtrl = chAnimCtrlRaw as JoltCharacterAnimController;
            if (player.JoinIndex == selfJoinIndex) {
                selfAnimCtrl = chAnimCtrl;
            }
            chAnimCtrl.ApplyTeamCue((uint)currCharacterDownsync.BulletTeamId, chConfig, useTeamCues);

            bool shouldInterpolate = (playerUd == oldUd);

            if (shouldInterpolate) {
                float dWx = (wx - chAnimCtrl.gameObject.transform.position.x);
                float dWy = (wy - chAnimCtrl.gameObject.transform.position.y);
                float dis2 = dWx * dWx + dWy * dWy;
                setCharacterGameObjectPosByInterpolation(null, currCharacterDownsync, chConfig, chAnimCtrl.gameObject, wx, wy, dtSeconds, dWx, dWy, dis2);
            } else {
                float effZ = calcEffCharacterZ(currCharacterDownsync, chConfig);
                newPosHolder.Set(wx, wy, effZ);
            }

            chAnimCtrl.gameObject.transform.position = newPosHolder; // [WARNING] Even if not selfPlayer, we have to set position of the other players regardless of new positions being visible within camera or not, otherwise outdated other players' node might be rendered within camera!
            int effFramesInChState = currCharacterDownsync.FramesInChState;
            if (0 < currCharacterDownsync.HitSelfStunFrames) {
                if (PbPrimitivesOverride.Instance.getUnderlying().NoSkill != currCharacterDownsync.ActiveSkillId && PbPrimitivesOverride.Instance.getUnderlying().NoSkillHit != currCharacterDownsync.ActiveSkillHit) {
                    var (skillConfig, bulletConfig) = FindBulletConfig(currCharacterDownsync.ActiveSkillId, currCharacterDownsync.ActiveSkillHit, PbPrimitivesOverride.Instance.getUnderlying(), PbSkillsOverride.Instance);
                    int deltaRdfCnt = (bulletConfig.MeleeHitSelfStunFrames - currCharacterDownsync.HitSelfStunFrames);
                    if (effFramesInChState > 1 + bulletConfig.StartupFrames + deltaRdfCnt) {
                        effFramesInChState -= deltaRdfCnt;
                    }
                    /*
                    Debug.Log($"@csharpTimerRdfId={csharpTimerRdfId}, self HitSelfStunFrames={currCharacterDownsync.HitSelfStunFrames}, oldFc={currCharacterDownsync.FramesInChState}, fr={currCharacterDownsync.FramesToRecover}, activeSkillId={currCharacterDownsync.ActiveSkillId}, activeSkillHit={currCharacterDownsync.ActiveSkillHit} for effFramesInChState calc, newEffFramesInChState={effFramesInChState}");
                    */
                }
            }
            chAnimCtrl.updateAnim(rdfId, playerUd, currCharacterDownsync, currCharacterDownsync.ChState, chConfig, effFramesInChState);

            if (debugDrawingEnabled && null != debugColliderPrefab) {
                lazyInitDebugColliderAnimPool(rdfId);
                var cacheGroupId = debugColliderAnimPool.CalcMeshType(currCharacterDownsync, chConfig);
                var (animCtrl, oldAnimUd) = debugColliderAnimPool.GetOrCreateAnimNode(playerUd, 0, chConfig, underlyingMap.transform);
                animCtrl.updateAnim(rdfId, playerUd, currCharacterDownsync, currCharacterDownsync.ChState, chConfig, 0);
                var cachedNewPosHolder = newPosHolder;
                newPosHolder.Set(newPosHolder.x, newPosHolder.y + animCtrl.GetCapsuleHalfHeight(), newPosHolder.z - 1);
                animCtrl.transform.position = newPosHolder;
                newPosHolder = cachedNewPosHolder;
            }

            // Add character vfx
            string sfxName = sfxSourceAnimPool.CalcSfxName(currCharacterDownsync, chConfig);
            if (!String.IsNullOrEmpty(sfxName)) {
                var (sfxHolder, oldSfxUd) = sfxSourceAnimPool.GetOrCreateAnimNode(playerUd, sfxName, chConfig, underlyingMap.transform);
                // [REMINDER] Same two rules as the bullet path: place it before updateAnim, and on the listener's
                // plane ("defaultGameplayCamZ") so only x/y drive the 3D distance. "newPosHolder" is deliberately not
                // used -- it is shared with the character placement earlier in this method.
                sfxHolder.gameObject.transform.position = new Vector3(wx, wy, defaultGameplayCamZ);
                sfxHolder.updateAnim(rdfId, playerUd, currCharacterDownsync, currCharacterDownsync.ChState, chConfig, currCharacterDownsync.FramesInChState);
            }

            playCharacterDamagedVfx(rdf.Id, currCharacterDownsync, chConfig, chAnimCtrl.gameObject, wx, wy, chAnimCtrl, playerUd, false, null);
        }

        for (int k = 0; k < rdf.NpcCount; k++) {
            var npc = rdf.Npcs[k];
            if (PbPrimitivesOverride.Instance.getUnderlying().TerminatingCharacterId == npc.Id) break;
            ulong npcUd = Bindings.APP_CalcNpcUserData(npc.Id);
            var currCharacterDownsync = npc.Chd;
            var chConfig = characters[currCharacterDownsync.SpeciesId];
            activeChdDictionary.Add(npcUd, currCharacterDownsync);
            observeBlownUpProbe(rdfId, currCharacterDownsync, npcUd);
            if (JoltCharacterAnimController.isDeadOrDying(currCharacterDownsync)) {
                JoltCharacterAnimController.markNpcDead(npcUd);
            }

            var (wx, wy) = (currCharacterDownsync.X, currCharacterDownsync.Y);

            var (chAnimCtrlRaw, oldUd) = npcAnimPool.GetOrCreateAnimNode(npcUd, currCharacterDownsync.SpeciesId, chConfig, underlyingMap.transform);
            var chAnimCtrl = chAnimCtrlRaw as JoltCharacterAnimController;
            chAnimCtrl.ApplyTeamCue((uint)currCharacterDownsync.BulletTeamId, chConfig, useTeamCues);
            bool shouldInterpolate = (npcUd == oldUd);

            if (shouldInterpolate) {
                float dWx = (wx - chAnimCtrl.gameObject.transform.position.x);
                float dWy = (wy - chAnimCtrl.gameObject.transform.position.y);
                float dis2 = dWx * dWx + dWy * dWy;
                shouldInterpolate = (dis2 <= npcInterpolationDis2Threshold); // [WARNING] In case NPC id assignment order was changed across rollback-chasing, we don't want to interpolate from too far away.
                if (shouldInterpolate) {
                    setCharacterGameObjectPosByInterpolation(null, currCharacterDownsync, chConfig, chAnimCtrl.gameObject, wx, wy, dtSeconds, dWx, dWy, dis2);
                } else {
                    float effZ = calcEffCharacterZ(currCharacterDownsync, chConfig);
                    newPosHolder.Set(wx, wy, effZ);
                }
            } else {
                float effZ = calcEffCharacterZ(currCharacterDownsync, chConfig);
                newPosHolder.Set(wx, wy, effZ);
            }

            chAnimCtrl.gameObject.transform.position = newPosHolder;

            chAnimCtrl.updateAnim(rdfId, npcUd, currCharacterDownsync, currCharacterDownsync.ChState, chConfig, currCharacterDownsync.FramesInChState);

            if (debugDrawingEnabled && null != debugColliderPrefab) {
                lazyInitDebugColliderAnimPool(rdfId);
                var cacheGroupId = debugColliderAnimPool.CalcMeshType(currCharacterDownsync, chConfig);
                var (animCtrl, oldAnimUd) = debugColliderAnimPool.GetOrCreateAnimNode(npcUd, 0, chConfig, underlyingMap.transform);
                animCtrl.updateAnim(rdfId, npcUd, currCharacterDownsync, currCharacterDownsync.ChState, chConfig, 0);
                var cachedNewPosHolder = newPosHolder;
                newPosHolder.Set(newPosHolder.x, newPosHolder.y + animCtrl.GetCapsuleHalfHeight(), newPosHolder.z - 1);
                animCtrl.transform.position = newPosHolder;
                newPosHolder = cachedNewPosHolder;
            }

            // Add character sfx; same placement/z rules as the player loop above. This is the ONLY character SFX the
            // NPC path emits today (NPC "CharacterConfig"s carry no movement SFX), i.e. the per-species dying one-shot.
            string npcSfxName = sfxSourceAnimPool.CalcSfxName(currCharacterDownsync, chConfig);
            if (!String.IsNullOrEmpty(npcSfxName)) {
                var (npcSfxHolder, oldNpcSfxUd) = sfxSourceAnimPool.GetOrCreateAnimNode(npcUd, npcSfxName, chConfig, underlyingMap.transform);
                npcSfxHolder.gameObject.transform.position = new Vector3(wx, wy, defaultGameplayCamZ);
                npcSfxHolder.updateAnim(rdfId, npcUd, currCharacterDownsync, currCharacterDownsync.ChState, chConfig, currCharacterDownsync.FramesInChState);
            }

            // Add character vfx
            float distanceAttenuationZ = Math.Abs(wx - selfPlayerWx) + Math.Abs(wy - selfPlayerWy);
            playCharacterDamagedVfx(rdf.Id, currCharacterDownsync, chConfig, chAnimCtrl.gameObject, wx, wy, chAnimCtrl, npcUd, isActiveBossNpc(in npc), selfAnimCtrl, isNpc: true);

            assignShouldShakeCameraIfApplicable(in npc);
        }

        if (BulletHitTrace.enabled) {
            BulletHitTrace.BeginRdf(rdfId, (int)rdf.BulletCount);
        }
        for (int k = 0; k < rdf.BulletCount; k++) {
            var bullet = rdf.Bullets[k];
            if (primitives.TerminatingBulletId == bullet.Id) break;
            var (skillConfig, bulletConfig) = FindBulletConfig(bullet.SkillId, bullet.ActiveSkillHit, PbPrimitivesOverride.Instance.getUnderlying(), PbSkillsOverride.Instance);
            if (null == skillConfig || null == bulletConfig) continue;
            if (BulletHitTrace.enabled && BulletHitTrace.Watches(bulletConfig.AnimName)) {
                BulletHitTrace.Add(bullet.BlState, bullet.FramesInBlState);
            }

            (newTlPosHolder.x, newTlPosHolder.y) = (bullet.X - bulletConfig.HitboxHalfSizeX, bullet.Y + bulletConfig.HitboxHalfSizeY); // Top-left

            (newTrPosHolder.x, newTrPosHolder.y) = (bullet.X + bulletConfig.HitboxHalfSizeX, bullet.Y + bulletConfig.HitboxHalfSizeY); // Top-right

            (newBrPosHolder.x, newBrPosHolder.y) = (bullet.X + bulletConfig.HitboxHalfSizeX, bullet.Y - bulletConfig.HitboxHalfSizeY); // bottom-right

            (newBlPosHolder.x, newBlPosHolder.y) = (bullet.X - bulletConfig.HitboxHalfSizeX, bullet.Y - bulletConfig.HitboxHalfSizeY); // bottom-left

            if (!bulletConfig.BeamCollision && !bulletConfig.BeamRendering) {
                if (!isGameObjPositionWithinCamera(newTlPosHolder) && !isGameObjPositionWithinCamera(newTrPosHolder) && !isGameObjPositionWithinCamera(newBlPosHolder) && !isGameObjPositionWithinCamera(newBrPosHolder)) {
                    if (BulletHitTrace.Watches(bulletConfig.AnimName)) {
                        BulletHitTrace.AddOffCameraCulled();
                        BulletHitTrace.Once("culled:" + bullet.Id, "rdf=" + rdfId + " id=" + bullet.Id + " state=" + bullet.BlState + " pos=(" + bullet.X + "," + bullet.Y + ") is OFF-CAMERA, its anim node was NOT updated this rdf");
                    }
                    continue;
                }
            }

            var bulletUd = Bindings.APP_CalcBulletUserData(bullet.Id);
            var (wx, wy) = (bullet.X, bullet.Y);
            newPosHolder.Set(wx, wy, bulletZ);
            Vector3 bulletVisualPos = newPosHolder;
            if (BulletState.StartUp == bullet.BlState
                && THUNDERBOLT_STRIKER_ANIM_NAME == bulletConfig.AnimName
                && (MultiHitType.FromVisionSeekOrDefault == bulletConfig.MhType || MultiHitType.FromPrevHitActual == bulletConfig.MhType)) {
                if (MultiHitType.FromVisionSeekOrDefault == bulletConfig.MhType && 0 == bullet.FramesInBlState) {
                    thunderBoltStartupAnchorYByOffenderUd.Remove(bullet.OffenderUd);
                }
                ulong anchorUd = 0 != bullet.TargetUd ? bullet.TargetUd : bullet.OffenderUd;
                if (0 != anchorUd) {
                    // The seeker's f0 is still above the caster; its first locked frame is f1. Striker is fixed from f0.
                    bool lockStarted = MultiHitType.FromPrevHitActual == bulletConfig.MhType || 1 <= bullet.FramesInBlState;
                    float startupAnchorY = 0f;
                    bool hasStartupAnchorY = lockStarted && thunderBoltStartupAnchorYByOffenderUd.TryGetValue(bullet.OffenderUd, out startupAnchorY);
                    if (!hasStartupAnchorY && tryGetCharacterSpriteTopY(anchorUd, out float targetSpriteTopY)) {
                        startupAnchorY = targetSpriteTopY + THUNDERBOLT_STARTUP_ORB_HALF_HEIGHT + THUNDERBOLT_STARTUP_ORB_HEAD_GAP;
                        if (lockStarted) thunderBoltStartupAnchorYByOffenderUd[bullet.OffenderUd] = startupAnchorY;
                        hasStartupAnchorY = true;
                    }
                    if (hasStartupAnchorY) bulletVisualPos.y = startupAnchorY;
                }
            }

            string sfxName = sfxSourceAnimPool.CalcSfxName(bullet, bulletConfig);
            SFXSourceAnimController.TraceSfxTransition(bulletUd, bullet.Id, sfxName, bullet.BlState);
            if (!String.IsNullOrEmpty(sfxName)) {
                var (sfxHolder, oldUd) = sfxSourceAnimPool.GetOrCreateAnimNode(bulletUd, sfxName, bulletConfig, underlyingMap.transform);
                // [REMINDER] Position BEFORE updateAnim, and on the LISTENER'S PLANE.
                // (1) Order: pooled nodes are parked at "effectivelyInfinitelyFar", so a source that starts playing
                //     before being placed begins at zero volume and its attack is lost.
                // (2) z: the sprite z offsets (bulletZ = -5, characterZ = 0) are draw order, not acoustics. The
                //     listener sits on the camera at "defaultGameplayCamZ", so leaving these on their sprite z would
                //     put every sound several units away in z alone and bury it. Pinning z here makes the 3D distance
                //     a pure x/y distance, which is what "distance" means in a 2D game.
                sfxHolder.gameObject.transform.position = new Vector3(wx, wy, defaultGameplayCamZ);
                sfxHolder.updateAnim(rdfId, bulletUd, bullet, bullet.BlState, bulletConfig, bullet.FramesInBlState);
            }

            // Hard constraint: ThunderBolt's seeker bullet is never rendered; it only locks the target and emits the Striker.
            if (PbPrimitivesOverride.ThunderBoltId == bullet.SkillId
                && 1 == bullet.ActiveSkillHit
                && MultiHitType.FromVisionSeekOrDefault == bulletConfig.MhType) {
                continue;
            }
            // The Hopper's startup arc used to show even when no different next victim existed, then vanish without
            // ever entering Active; keep it hidden until it has actually acquired a target and is firing.
            if (PbPrimitivesOverride.ThunderBoltId == bullet.SkillId
                && 3 == bullet.ActiveSkillHit
                && (BulletState.StartUp == bullet.BlState || BulletState.Vanishing == bullet.BlState)) {
                continue;
            }

            /*
            [Hit VFX] A Hit-STATE bullet is the engine-spawned hit copy ("BaseBattle::addBlHitToNextFrame"), not the
            live bullet itself. When its config names a "HitVfxAnimName", the copy renders THAT prefab's "Hit" clip
            instead of the hitting bullet's own prefab -- this is how different skills get different hit sparks while
            sharing one slash-arc prefab (e.g. all melee slashes use "MeleeSlash2"). The shallow clone only swaps
            "AnimName", so "HitAnimRdfCnt" and friends stay intact; the clone's cache group is the effective name, so
            hit copies pool their own nodes.

            Resolve the HitVfx substitution before the renderability test: an attached Melee whiptip may hide its live
            bullet art (AnimName empty) while still asking for its hit spark and the damage-number child that lives on
            the same JoltBulletAnimController.
            */
            var effBulletConfig = bulletConfig;
            if (BulletState.Hit == bullet.BlState && !String.IsNullOrEmpty(bulletConfig.HitVfxAnimName)) {
                effBulletConfig = new BulletConfig(bulletConfig) { AnimName = bulletConfig.HitVfxAnimName };
            }
            if (!String.IsNullOrEmpty(effBulletConfig.AnimName)) {
                var (bulletAnimHolder, oldUd) = bulletAnimPool.GetOrCreateAnimNode(bulletUd, effBulletConfig.AnimName, effBulletConfig, underlyingMap.transform);
                bulletAnimHolder.damageDealedIndicatorPrefab = damageIndicatorPrefab;
                bulletAnimHolder.gameObject.transform.position = bulletVisualPos;
                bulletAnimHolder.updateAnim(rdfId, bulletUd, bullet, bullet.BlState, effBulletConfig, bullet.FramesInBlState);
            }

            if (debugDrawingEnabled && null != debugColliderPrefab) {
                if (BulletState.Active == bullet.BlState) {
                    bool shouldRenderDebugDraw = true;
                    if (BulletType.Melee == bulletConfig.BType && 0 >= bullet.FramesInBlState) {
                        shouldRenderDebugDraw = false;
                    }
                    if (shouldRenderDebugDraw) {
                        lazyInitDebugColliderAnimPool(rdfId);
                        var cacheGroupId = debugColliderAnimPool.CalcMeshType(bullet, bulletConfig);
                        var (animCtrl, oldUd) = debugColliderAnimPool.GetOrCreateAnimNode(bulletUd, cacheGroupId, bulletConfig, underlyingMap.transform);
                        animCtrl.updateAnim(rdfId, bulletUd, bullet, bullet.BlState, bulletConfig, 0);
                        newPosHolder.Set(newPosHolder.x, newPosHolder.y, newPosHolder.z - 1);
                        animCtrl.transform.position = newPosHolder;
                        newPosHolder.Set(newPosHolder.x, newPosHolder.y, newPosHolder.z + 1);
                    }
                }
            }
        }

        if (BulletHitTrace.enabled) {
            BulletHitTrace.EndRdf();
        }

        for (int k = 0; k < rdf.DynamicTrapCount; k++) {
            var tp = rdf.DynamicTraps[k];
            if (PbPrimitivesOverride.Instance.getUnderlying().TerminatingTrapId == tp.Id) break;
            ulong trapUd = Bindings.APP_CalcTrapUserData(tp.Id);
            var tpConfigFromTiled = resolveTrapConfigForRdf(trapUd, tp);
            // Different trap prefabs can share a tpt (FlyingPlatform and MerryGoRoundTrap are both RigidToy);
            // the Addressable name is the visual identity, not the physics trap type.
            var (tpAnimCtrl, oldUd) = trapAnimPool.GetOrCreateAnimNode(trapUd, tpConfigFromTiled.Name, tpConfigFromTiled, underlyingMap.transform);
            if (trapUd != oldUd) {
                tpAnimCtrl.SetAbsScale(tpConfigFromTiled.RenderBoxHalfSizeX, tpConfigFromTiled.RenderBoxHalfSizeY);
            }
            TrapState effTpState = tp.TrapState;
            int effFramesInTpState = tp.FramesInTrapState;
            var (wx, wy) = (tp.X, tp.Y);
            newPosHolder.Set(wx, wy, trapZ);

            tpAnimCtrl.gameObject.transform.position = newPosHolder;
            tpAnimCtrl.updateAnim(rdfId, trapUd, tp, effTpState, tpConfigFromTiled, effFramesInTpState);

            if (debugDrawingEnabled && null != debugColliderPrefab) {
                lazyInitDebugColliderAnimPool(rdfId);
                var cacheGroupId = debugColliderAnimPool.CalcMeshType(tp, tpConfigFromTiled);
                var (debugAnimCtrl, oldDebugUd) = debugColliderAnimPool.GetOrCreateAnimNode(trapUd, cacheGroupId, tpConfigFromTiled, underlyingMap.transform);
                debugAnimCtrl.transform.position = new Vector3(wx, wy, trapZ - 1f);
                debugAnimCtrl.updateAnim(rdfId, trapUd, tp, effTpState, tpConfigFromTiled, 0);
            }

        }

        for (int k = 0; k < rdf.TriggerCount; k++) {
            var trigger = rdf.Triggers[k];
            if (PbPrimitivesOverride.Instance.getUnderlying().TerminatingTriggerId == trigger.Id) break;
            ulong triggerUd = Bindings.APP_CalcTriggerUserData(trigger.Id);
            activeTriggerDictionary[triggerUd] = trigger;
            var triggerConfigFromTiled = triggerUdToConfigFromTiled[triggerUd];

            if (!triggerConfigFromTiled.ShouldRender) {
                continue;
            }

            var (trAnimCtrl, oldUd) = triggerAnimPool.GetOrCreateAnimNode(triggerUd, trigger.Trt, triggerConfigFromTiled, underlyingMap.transform);
            if (triggerUd != oldUd) {
                trAnimCtrl.SetAbsScale(triggerConfigFromTiled.RenderBoxHalfSizeX, triggerConfigFromTiled.RenderBoxHalfSizeY);
            }

            var (wx, wy) = (trigger.X, trigger.Y);

            newPosHolder.Set(wx, wy, triggerZ);

            trAnimCtrl.gameObject.transform.position = newPosHolder;

            trAnimCtrl.updateAnim(rdfId, triggerUd, trigger, trigger.State, triggerConfigFromTiled, trigger.FramesInState);
        }

        for (int k = 0; k < rdf.PickableCount; k++) {
            var pickable = rdf.Pickables[k];
            if (PbPrimitivesOverride.Instance.getUnderlying().TerminatingPickableId == pickable.Id) break;
            ulong ud = Bindings.APP_CalcPickableUserData(pickable.Id);

            var pickableConfig = PbPickablesOverride.Instance.getUnderlying()[pickable.PickupType];

            var (animCtrl, oldUd) = pickableAnimPool.GetOrCreateAnimNode(ud, pickable.PickupType, pickableConfig, underlyingMap.transform);

            var (wx, wy) = (pickable.X, pickable.Y);

            newPosHolder.Set(wx, wy, trapZ);

            animCtrl.gameObject.transform.position = newPosHolder;

            animCtrl.updateAnim(rdfId, ud, pickable, pickable.PkState, pickableConfig, pickable.FramesInPkState);

            // "PickableConfig" carries no SFX field, so the pickup jingle is a frontend concern: fire a
            // one-shot on the first render frame that sees this pickable consumed by SELF. The consumed
            // record lives for about one frame before "leftShiftDeadPickables" culls it, and rollback can
            // replay that frame — the id set dedups both cases.
            if (PickableState.Pconsumed == pickable.PkState && GetSelfUd() == pickable.PickerUd && locallyConsumedPickableIds.Add(pickable.Id)) {
                playPickupSfx(pickable.PickupType, rdfId);
                float fxWx = wx, fxWy = wy;
                if (PbPrimitivesOverride.Instance.getUnderlying().Pkts.Coin == pickable.PickupType) {
                    // The coin "rising star" starts at the picker's torso: character.Y is the feet/bottom, plus the
                    // species' default capsule half height (not a shrinked/lay-down/dying state override).
                    if (activeChdDictionary.TryGetValue(pickable.PickerUd, out var pickerChd) && null != pickerChd
                        && characters.TryGetValue(pickerChd.SpeciesId, out var pickerCfg) && null != pickerCfg) {
                        fxWx = pickerChd.X;
                        fxWy = pickerChd.Y + pickerCfg.CapsuleHalfHeight;
                    }
                }
                spawnPickupFeedback(pickable.PickupType, fxWx, fxWy, trapZ, pickableConfig.Amount1);
            }
        }

        if (null != stepResultHolder) {
            for (int k = 0; k < stepResultHolder.AimingRayCount; k++) {
                var aimingRay = stepResultHolder.AimingRays[k];

                // A dead or dying character has no aiming ray to show. Skipping its update also lets "HideInactiveAnimNodes"
                // park (and recycle) the ray's node instead of leaving its last segment on screen.
                CharacterDownsync rayOffenderChd = null;
                bool rayOffenderPresent = activeChdDictionary.TryGetValue(aimingRay.OffenderUd, out rayOffenderChd);
                if (!rayOffenderPresent || JoltCharacterAnimController.isDeadOrDying(rayOffenderChd)
                    || JoltCharacterAnimController.isRetiredDeadNpc(aimingRay.OffenderUd)) {
                    // No live body to attach it to (already retired from the frame) or a body already known dead:
                    // no aiming ray to show. The retirement set also covers a frame that still carries the corpse alive.
                    AimTrace.noteSuppressedRay(rdfId, aimingRay.OffenderUd, rayOffenderChd);
                    continue;
                }

                var (animCtrl, oldUd) = aimingRayAnimPool.GetOrCreateAnimNode(aimingRay.OffenderUd, cacheGroupId: 0, insConfig: 0, underlyingMap.transform);
        animCtrl.applyAimRayColor(resolveBulletTeamIdOfUd(aimingRay.OffenderUd));
                animCtrl.updateAnim(rdfId, aimingRay.OffenderUd, aimingRay, 0, 0, 0);

                // [AIM] The engine rotates its bullet offset around the character's FEET while the aiming arm rotates around
                // its SHOULDER, so the two drift apart as soon as the aim is angled (most visibly when facing left). Keep the
                // engine's direction and length, but move the START onto the arm's muzzle so the ray leaves the barrel.
                float rayDx = aimingRay.EdX - aimingRay.StX, rayDy = aimingRay.EdY - aimingRay.StY;
                float rayStX = aimingRay.StX, rayStY = aimingRay.StY;
                JoltCharacterAnimController offenderAnimCtrl = null;
                bool offenderFound = npcAnimPool.TryGetActiveAnimNode(aimingRay.OffenderUd, out offenderAnimCtrl);
                if (!offenderFound) {
                    offenderFound = playerAnimPool.TryGetActiveAnimNode(aimingRay.OffenderUd, out offenderAnimCtrl);
                }
                Vector3 muzzle;
                if (offenderFound && null != offenderAnimCtrl && offenderAnimCtrl.TryGetAimingMuzzleWorld(out muzzle)) {
                    rayStX = muzzle.x;
                    rayStY = muzzle.y;
                }

                var (wStX, wStY) = (rayStX + 0.5f * rayDx, rayStY + 0.5f * rayDy);

                newPosHolder.Set(wStX, wStY, 0);
                animCtrl.transform.position = newPosHolder;
            }

            for (int k = 0; k < stepResultHolder.PreparedTriggerUdsCnt; k++) {
                var preparedTriggerUd = stepResultHolder.PreparedTriggerUds[k];
                var trigger = activeTriggerDictionary[preparedTriggerUd];
                var triggerConfigFromTiled = triggerUdToConfigFromTiled[preparedTriggerUd];

                // Regular triggers place the press-F hint above their authored box. The Reflecting Pool chest uses a
                // deliberately wide/tall pickup sensor (so it is easy to enter), which would push that formula far
                // above the screen; anchor its hint just above the rendered chest instead.
                float hintOffsetY = (ReflectingPoolConsts.Trt == triggerConfigFromTiled.Trt)
                    ? triggerConfigFromTiled.RenderBoxHalfSizeY * 2f + 0.6f
                    : triggerConfigFromTiled.BoxHalfSizeY * 2f;
                var (wx, wy) = (trigger.X, trigger.Y + hintOffsetY);

                var (gameplayBtnsHintCtrl, oldUd) = gameplayBtnsHintAnimPool.GetOrCreateAnimNode(preparedTriggerUd, triggerConfigFromTiled.Trt, triggerConfigFromTiled, underlyingMap.transform);

                newPosHolder.Set(wx, wy, bulletZ);

                gameplayBtnsHintCtrl.gameObject.transform.position = newPosHolder;

                gameplayBtnsHintCtrl.updateAnim(rdfId, preparedTriggerUd, trigger, TriggerState.TrReady, triggerConfigFromTiled, 0);
            }
        }

        playerAnimPool.HideInactiveAnimNodes(rdfId);
        npcAnimPool.HideInactiveAnimNodes(rdfId);
        bulletAnimPool.HideInactiveAnimNodes(rdfId);
        trapAnimPool.HideInactiveAnimNodes(rdfId);
        triggerAnimPool.HideInactiveAnimNodes(rdfId);
        inplaceHpBarAnimPool.HideInactiveAnimNodes(rdfId);
        aimingRayAnimPool.HideInactiveAnimNodes(rdfId);
        pickableAnimPool.HideInactiveAnimNodes(rdfId);
        gameplayBtnsHintAnimPool.HideInactiveAnimNodes(rdfId);
        sfxSourceAnimPool.HideInactiveAnimNodes(rdfId);

        if (debugDrawingEnabled) {
            if (null != debugColliderAnimPool) {
                debugColliderAnimPool.HideInactiveAnimNodes(rdfId);
            } else if (null != debugColliderPrefab) {
                lazyInitDebugColliderAnimPool(rdfId);
                debugColliderAnimPool.HideInactiveAnimNodes(rdfId);
            }
        } else if (null != debugColliderAnimPool) {
            // [WARNING] The overlay was switched OFF. Retire whatever it left on screen: the per-entity update blocks above
            // are all guarded by "debugDrawingEnabled", so from now on these nodes are never updated again and
            // "HideInactiveAnimNodes" would never see them as unused -- they used to stay frozen in mid-air (e.g. a capsule
            // left at the player's last airborne position) until the map was rebuilt. Idempotent: the second call finds
            // "activeAnimNodes" empty and returns immediately.
            debugColliderAnimPool.HideAllAnimNodes();
        }
        onAppliedRdf(rdf);
    }

    /// <summary>
    /// [M3-2] Text-free pickup VFX at the picked-up item: a coloured burst on the overlay canvas (gold
    /// coin star, soft green heal ring/dots, blue mana, large gold crystal ring+star). Paired with the
    /// per-type pickup SFX; no floating text.
    /// </summary>
    private void spawnPickupFeedback(in uint pickupType, in float wx, in float wy, in float wz, in int amount) {
        // Non-coin pickups keep their item-height nudge. Coin already arrives with picker feet + capsule half height.
        float spawnY = (PbPrimitivesOverride.Instance.getUnderlying().Pkts.Coin == pickupType) ? wy : (wy + 0.4f);
        PickupBurstFx.Spawn(gameplayCamera, new Vector3(wx, spawnY, wz), pickupType, amount);
    }
#nullable enable

    protected bool shouldShakeCamera = false;
    protected bool skipInterpolation = false;
    protected bool forceCameraTeleport = false;

    protected virtual float calcEffCharacterZ(CharacterDownsync currCd, CharacterConfig chConfig) {
        bool isNonAttacking = false; // TODO
        if (!isNonAttacking) {
            return flyingCharacterZ - 1;
        } else {
            return (!currCd.OmitGravity && !chConfig.OmitGravity) ? characterZ : flyingCharacterZ;
        }
    }

    protected void setCharacterGameObjectPosByInterpolation(CharacterDownsync? prevCharacterDownsync, CharacterDownsync currCharacterDownsync, CharacterConfig chConfig, GameObject chGameObj, in float newWx, in float newWy, in float dtSeconds, in float dWx, in float dWy, in float dis2) {
        float effZ = calcEffCharacterZ(currCharacterDownsync, chConfig);
        if (skipInterpolation) {
            newPosHolder.Set(newWx, newWy, effZ);
            return;
        }
        bool justDead = (null != prevCharacterDownsync && (CharacterState.Dying == prevCharacterDownsync.ChState || 0 >= prevCharacterDownsync.Hp));
        justDead |= (0 < currCharacterDownsync.NewBirthRdfCountdown);
        if (justDead) {
            // Revived from Dying state.
            newPosHolder.Set(newWx, newWy, effZ);
            return;
        }

        float dtSecondsSquared = (dtSeconds * dtSeconds);
        var speedReachable2 = (currCharacterDownsync.VelX * currCharacterDownsync.VelX + currCharacterDownsync.VelY * currCharacterDownsync.VelY) * dtSecondsSquared;
        float defaultSpeedReachable2 = (chConfig.Speed * chConfig.Speed) * dtSecondsSquared;
        float maxReachable2 = Math.Max(speedReachable2, defaultSpeedReachable2);
        //float tolerance2 = 0.01f * maxReachable2;
        //float dis2Bias = Math.Abs(dis2-maxReachable2);
        if (dis2 <= maxReachable2) {
            newPosHolder.Set(newWx, newWy, effZ);
        } else {
            float invMag = InvSqrt32(dis2);
            float ratio = 0;
            if (0 < speedReachable2 && speedReachable2 > defaultSpeedReachable2) {
                float speedReachable = speedReachable2 * InvSqrt32(speedReachable2);
                ratio = speedReachable * invMag;
            } else {
                ratio = chConfig.Speed * dtSeconds * invMag;
            }
            ratio *= 1.5f; // [WARNING] Empirically, either "speedReachable" or "chConfigSpeedReachable" could be too small when being dragged by a Rider (i.e. with hardPushback)
            if (ratio > 1.0f) ratio = 1.0f;
            float interpolatedWx = chGameObj.transform.position.x + ratio * dWx;
            float interpolatedWy = chGameObj.transform.position.y + ratio * dWy;
            newPosHolder.Set(interpolatedWx, interpolatedWy, effZ);
        }
    }
#nullable disable

    protected virtual void resetLevelIdAndBgm() {

    }

    protected bool isBattleResultSet(StepResult stepResult) {
        if (null == stepResult) return false;
        if (null == stepResult.FulfilledTriggers) return false;
        for (int i = 0; i < stepResult.FulfilledTriggersCnt; i++) {
            var fulfilledTrigger = stepResult.FulfilledTriggers[i];
            if (PbPrimitivesOverride.Instance.getUnderlying().Trts.Victory == fulfilledTrigger.Trt) {
                return true;
            }
        }
        return false;
    }

    /// <summary>
    /// Whether the given NPC is the "active boss" -- the one whose top-centre HP heading ("bossBattleHeading")
    /// is displayed. When true, that NPC's floating in-place HP bar is suppressed so the two bars don't draw on
    /// top of each other. Base maps have no boss; the offline map overrides this with its "bossSpeciesSet" +
    /// activation check.
    /// </summary>
    protected virtual bool isActiveBossNpc(in NpcCharacterDownsync npc) {
        return false;
    }

    public void showInplaceHpBar(int rdfId, CharacterDownsync currCharacterDownsync, float wx, float wy, ulong lookupKey, CharacterConfig chConfig) {
        if (hideInplaceHpBars || chConfig.HideInplaceHpBar) return;

        var (inplaceHpBarAnimCtrl, oldUd) = inplaceHpBarAnimPool.GetOrCreateAnimNode(lookupKey, chConfig.SpeciesId, chConfig, underlyingMap.transform);

        newPosHolder.Set(wx, wy + chConfig.CapsuleRadius + chConfig.CapsuleHalfHeight + chConfig.InplacePromptYOffset, inplaceHpBarZ);

        inplaceHpBarAnimCtrl.gameObject.transform.position = newPosHolder;

        inplaceHpBarAnimCtrl.updateAnim(rdfId, lookupKey, currCharacterDownsync, currCharacterDownsync.ChState, chConfig, currCharacterDownsync.FramesInChState);
    }

    public bool playCharacterDamagedVfx(int rdfId, CharacterDownsync currCharacterDownsync, CharacterConfig chConfig, GameObject theGameObj, float wx, float wy, JoltCharacterAnimController chAnimCtrl, ulong lookupKey, bool isActiveBoss, JoltCharacterAnimController attackerAnimCtrl = null, bool isNpc = false) {
        chAnimCtrl.SetCrackOpacity(0f);

        // [REMINDER] ONE spark per damage EVENT, not per frame.
        // Do NOT gate on "countdown == DefaultFramesToShowDamaged": the render path observes the countdown already
        // partly decremented (max is 72, first observed value was 70), so an equality check almost never matches.
        // Instead detect the event by the countdown going UP (a hit refreshes it toward the max) or turning non-zero
        // from zero. "HitStopRules.Decide" keeps rollback re-applies from firing it twice by dropping an event whose
        // rdfId is not newer than the last accepted one for this lookup key.
        int cd = currCharacterDownsync.DamagedHintRdfCountdown;
        // Severity comes from the actual HP drop, so light/medium/heavy/kill are not guesses about the animation.
        int hp = currCharacterDownsync.Hp;
        // A killing blow can land in the same frame the character enters Dying, where the ordinary "countdown
        // went up" event is unreliable; "HitStopRules" detects it from the HP crossing zero instead and gives it
        // its own beat. NOTE: the hit spark is driven by the bullet's own "Vanishing" clip in JoltBulletAnimController.
        HitStopDecision hitStopDecision = hitStopTracker.Observe(lookupKey, rdfId, hp, cd, CharacterState.Dying == currCharacterDownsync.ChState, isActiveBoss, supportsHitStop);
        observeFirstHitProbe(rdfId, currCharacterDownsync, lookupKey, isNpc, isActiveBoss, in hitStopDecision);

        if (!hideInplaceHpBars) {
            if (!isActiveBoss && !chConfig.HideInplaceHpBar && lookupKey != Bindings.APP_CalcPlayerUserData(selfPlayerInfo.JoinIndex) && CharacterState.Dying != currCharacterDownsync.ChState && 0 < currCharacterDownsync.DamagedHintRdfCountdown) {
                showInplaceHpBar(rdfId, currCharacterDownsync, wx, wy, lookupKey, chConfig);
            }
        }

        if (null != currCharacterDownsync.DebuffList) {
            for (int i = 0; i < currCharacterDownsync.DebuffList.Count; i++) {
                Debuff debuff = currCharacterDownsync.DebuffList[i];
                if (primitives.TerminatingDebuffSpeciesId == debuff.SpeciesId) break;
                if (0 >= debuff.Stock || !debuffConfigs.TryGetValue(debuff.SpeciesId, out DebuffConfig debuffConfig)) continue;
                switch (debuffConfig.Type) {
                    case DebuffType.FrozenPositionLocked:
                        chAnimCtrl.SetCrackOpacity(0.90f);
                        if (!isNoOpForFrozenPose(currCharacterDownsync.ChState)) {
                            chAnimCtrl.updateAnim(rdfId, lookupKey, currCharacterDownsync, CharacterState.Atked1, chConfig, currCharacterDownsync.FramesInChState);
                        }
                        break;
                    case DebuffType.PositionLockedOnly:
                        showParalyzeVfx(lookupKey, theGameObj, chConfig, wx, wy, rdfId);
                        break;
                }
            }
        }

        /*
        [REMINDER] Request hitstop AFTER the debuff pose override above: "pause" turns later updateAnim calls into no-ops,
        and a Frozen victim must hold Atked1 even on the rdf the simulation enters BlownUp1. Requesting it earlier would
        freeze the BlownUp1 frame for the whole hitstop instead of the Frozen pose.
        */
        if (hitStopDecision.ShouldEmit) {
            if (hitStopDecision.IsKill) {
                LastKillHitStopSeconds = hitStopDecision.Seconds;
                LastKillHitStopKind = hitStopDecision.Kind;
            }
            requestHitStop(hitStopDecision.Seconds, chAnimCtrl, attackerAnimCtrl, hitStopDecision.Kind);
            Debug.Log($"[HitStopProbe] rdfId={rdfId} lookupKey={lookupKey} kind={hitStopDecision.Kind} seconds={hitStopDecision.Seconds:F3} isKill={hitStopDecision.IsKill} isBossKill={hitStopDecision.IsBossKill} damage={hitStopDecision.Damage} hp={hp} prevHp={(hitStopDecision.HadPreviousHp ? hitStopDecision.PreviousHp : -1)}");
        } else if (hitStopDecision.DuplicateSuppressed) {
            Debug.Log($"[HitStopProbe] duplicateSuppressed rdfId={rdfId} lookupKey={lookupKey} lastEmittedRdfId={hitStopDecision.LastEmittedRdfId} hp={hp} cd={cd}");
        }

        return true;
    }

    private static bool isNoOpForFrozenPose(CharacterState state) {
        // Frozen keeps the Atked1 hit pose for the whole debuff, including the simulation's BlownUp1 ->
        // LayDown1 -> GetUp1 knock-down chain; only death/transform states take over the animation.
        return CharacterState.Dying == state
            || CharacterState.Dimmed == state
            || CharacterState.Awaking == state;
    }

    private void hideParalyzeVfxForNextRdf() {
        foreach (var entry in paralyzeVfxByLookupKey.Values) {
            if (null != entry.gameObject && entry.gameObject.activeSelf) {
                entry.gameObject.SetActive(false);
            }
        }
    }

    private void clearParalyzeVfxCache() {
        foreach (var entry in paralyzeVfxByLookupKey.Values) {
            if (null != entry && null != entry.gameObject) Destroy(entry.gameObject);
        }
        paralyzeVfxByLookupKey.Clear();
    }

    private void showParalyzeVfx(ulong lookupKey, GameObject victimGameObject, CharacterConfig chConfig, float wx, float wy, int rdfId) {
        if (!paralyzeVfxByLookupKey.TryGetValue(lookupKey, out ParalyzeVfxEntry entry) || null == entry || null == entry.gameObject) {
            if (null != entry) paralyzeVfxByLookupKey.Remove(lookupKey);
            entry = buildParalyzeVfx(lookupKey);
            paralyzeVfxByLookupKey[lookupKey] = entry;
        }
        if (!entry.gameObject.activeSelf) entry.gameObject.SetActive(true);

        // Shallow band: 1/3 of the old full-height span and 2/3 of the old horizontal spread, centred on the victim's
        // capsule (whose downsync position is at the feet, so the capsule center is halfHeight + radius above it).
        float radius = Mathf.Max(0.24f, chConfig.CapsuleRadius) * PARALYZE_VFX_WIDTH_SCALE;
        float capsuleHalfHeight = chConfig.CapsuleHalfHeight + chConfig.CapsuleRadius;
        float fullHeight = Mathf.Max(0.42f, capsuleHalfHeight) * 2f * PARALYZE_VFX_HEIGHT_SCALE;
        float bottomY = wy + capsuleHalfHeight - 0.5f * fullHeight;
        float z = victimGameObject.transform.position.z;
        for (int arc = 0; arc < entry.arcs.Length; ++arc) {
            LineRenderer line = entry.arcs[arc];
            if (null == line) continue;
            float baseX = wx + (arc - 1) * radius;
            for (int p = 0; p < PARALYZE_VFX_POINT_COUNT; ++p) {
                float t = p / (float)(PARALYZE_VFX_POINT_COUNT - 1);
                uint h = (uint)(rdfId * 73856093) ^ (uint)((int)(lookupKey & 0x7fffffffUL) * 19349663) ^ (uint)(arc * 83492791 + p * 2654435761u);
                h ^= h >> 16;
                h *= 0x7feb352du;
                h ^= h >> 15;
                float noise = ((h & 0xffffu) / 65535f) - 0.5f;
                float zig = (0 == p || PARALYZE_VFX_POINT_COUNT - 1 == p) ? 0f : noise * radius * 2.1f;
                float x = baseX + zig + (arc - 1) * radius * 0.22f * Mathf.Sin(rdfId * 0.25f + p);
                line.SetPosition(p, new Vector3(x, bottomY + t * fullHeight, z));
            }
        }
    }

    private ParalyzeVfxEntry buildParalyzeVfx(ulong lookupKey) {
        if (null == paralyzeVfxMaterial) {
            var shader = Shader.Find("MonsterInsight/SpriteBright");
            if (null == shader) shader = Shader.Find("Sprites/Default");
            paralyzeVfxMaterial = new Material(shader);
        }
        var entry = new ParalyzeVfxEntry {
            gameObject = new GameObject("ParalyzeVfx_" + lookupKey),
            arcs = new LineRenderer[PARALYZE_VFX_ARC_COUNT]
        };
        entry.gameObject.transform.SetParent(underlyingMap.transform, false);
        for (int i = 0; i < entry.arcs.Length; ++i) {
            /*
            Unity allows only ONE Renderer (LineRenderer included) per GameObject: a second
            "AddComponent<LineRenderer>" on the same object returns null and logs
            "already added to the game object!", which used to throw an NPE in this loop and abort
            the rest of the frame's character/bullet updates. Give every arc its own child object.
            */
            var arcGo = new GameObject("Arc_" + i);
            arcGo.transform.SetParent(entry.gameObject.transform, false);
            var arc = arcGo.AddComponent<LineRenderer>();
            if (null == arc) continue;
            arc.useWorldSpace = true;
            arc.positionCount = PARALYZE_VFX_POINT_COUNT;
            arc.widthMultiplier = 0.045f;
            arc.numCapVertices = 2;
            arc.numCornerVertices = 2;
            arc.sharedMaterial = paralyzeVfxMaterial;
            arc.sortingLayerName = "Character";
            arc.sortingOrder = 32000 + i;
            arc.startColor = new Color(1f, 0.84f, 0.18f, 0.85f);
            arc.endColor = new Color(1f, 0.96f, 0.55f, 0.25f);
            arc.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
            arc.receiveShadows = false;
            entry.arcs[i] = arc;
        }
        return entry;
    }

    public bool isGameObjPositionWithinCamera(in Vector3 positionHolder) {
        var posInMainCamViewport = gameplayCamera.WorldToViewportPoint(positionHolder);
        return (0f <= posInMainCamViewport.x && posInMainCamViewport.x <= 1f && 0f <= posInMainCamViewport.y && posInMainCamViewport.y <= 1f && 0f < posInMainCamViewport.z);
    }

    public (float, float) calcOffCameraCenterRatioSquared(in Vector3 positionHolder) {
        var posInMainCamViewport = gameplayCamera.WorldToViewportPoint(positionHolder);
        float dx = posInMainCamViewport.x - 0.5f;
        float dy = posInMainCamViewport.y - 0.5f;
        return (dx * dx, dy * dy);
    }

    public void pauseAllAnimatingCharacters(bool toPause) {
        if (null != iptmgr) iptmgr.gameObject.SetActive(!toPause);
        setCharacterAnimationsPaused(toPause);
    }

    /// <summary>Pauses/unpauses the character animators without changing "iptmgr" visibility.</summary>
    protected void setCharacterAnimationsPaused(bool toPause) {
        for (int k = 0; k < roomCapacity && k < rdfHolder.Players.Count; k++) {
            var player = rdfHolder.Players[k];
            var playerUd = APP_CalcPlayerUserData(player.JoinIndex);
            var chConfig = PbCharactersOverride.Instance.getUnderlying()[player.Chd.SpeciesId];
            var (chAnimCtrl, oldUd) = playerAnimPool.GetOrCreateAnimNode(playerUd, player.Chd.SpeciesId, chConfig, underlyingMap.transform);
            chAnimCtrl.pause(toPause);
        }

        for (int k = 0; k < rdfHolder.NpcCount; k++) {
            var npc = rdfHolder.Npcs[k];
            if (PbPrimitivesOverride.Instance.getUnderlying().TerminatingCharacterId == npc.Id) break;
            var npcUd = APP_CalcNpcUserData(npc.Id);
            var chConfig = PbCharactersOverride.Instance.getUnderlying()[npc.Chd.SpeciesId];
            var (chAnimCtrl, oldUd) = npcAnimPool.GetOrCreateAnimNode(npcUd, npc.Chd.SpeciesId, chConfig, underlyingMap.transform);
            if (null == chAnimCtrl) continue;
            chAnimCtrl.pause(toPause);
        }
    }

    public virtual void OnSettingsClicked() { }

    protected void popupErrStackPanel(string msg) {
        if (null == errStackLogPanelObj) {
            errStackLogPanelObj = Instantiate(errStackLogPanelPrefab, new Vector3(canvas.transform.position.x, canvas.transform.position.y, +5), Quaternion.identity, canvas.transform);
        }
        var errStackLogPanel = errStackLogPanelObj.GetComponent<ErrStackLogPanel>();
        errStackLogPanel.content.text = msg;
    }

    protected bool debugDrawingEnabled = false;
    public GameObject debugColliderPrefab;
    public GameObject loadDebugColliderPrefab() {
        return debugColliderPrefab;
    }

    protected JoltDebugColliderAnimPool debugColliderAnimPool = null;
}
