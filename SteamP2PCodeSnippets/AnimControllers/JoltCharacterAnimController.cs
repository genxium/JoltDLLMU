using JoltCSharp;
using jtshared;
using System;
using System.Collections.Generic;
using System.Collections.Immutable;
using UnityEngine;
using static jtshared.CharacterState;

public class JoltCharacterAnimController : AbstractCacheableAnimNode<CharacterDownsync, CharacterState, CharacterConfig, uint> {
    public JoltCharacterAnimController() {
        SetUd(PbPrimitivesOverride.Instance.getUnderlying().TerminatingCharacterId);
        SetCacheGroupId(PbPrimitivesOverride.Instance.getUnderlying().ChSpecies.None);
    }

    private const int TARGET_LAYER = 0; // We have only 1 layer, i.e. the baseLayer, playing at any time

    private string MATERIAL_REF_FLASH_INTENSITY = "_FlashIntensity";
    private const float DODGE_FLASH_INTENSITY = 1.0f;
    // Gold with a light touch; the character shaders blend RGB only, so "applyFlash" folds this alpha into the intensity.
    private static readonly Color DODGE_FLASH_COLOR = new Color(1f, 0.84f, 0f, 0.35f);
    /*
    [3D] A prefab that ships a SkinnedMeshRenderer instead of a SpriteRenderer is a rigged character driven by the same
    CharacterState clips. Its flash parameters go to per-instance copies of every render material, so hit/dodge flashes
    stay isolated per character just like the 2D SpriteRenderer path.
    */
    private bool is3dCharacter = false;
    // The root is not animated by the FBX clips, so its prefab scale is the one place a 3D model can be resized
    // without the Animator overwriting a rig/armature child back to 1.
    private Vector3 baseVisualScale3d = Vector3.one;
    // [ACROBAT1] Atk1 leans the whole rig forward around the feet. The root is not keyed by the FBX clips and all bones
    // descend from it, so composing this with the facing yaw reliably tilts the body; the team ground marker is
    // counter-rotated so it stays flat on the floor.
    private const float ACROBAT1_ATK1_FORWARD_LEAN_DEG = 20f;
    private const int ACROBAT1_ATK1_LEAN_RAMP_RDF = 10;
    private const int ACROBAT1_ATK1_LEAN_SETTLE_RDF = 12;
    private Material[] flashMaterials3d = null;
    // Fraction of the dodge window spent ramping up, and the same at the end; the middle stays at full intensity.
    private const float DODGE_FLASH_RAMP = 0.2f;
    // Extra silhouette size at full flash, as a multiplier offset (0.12 = 12% bigger). The flash alone competes against the HDR "_Color" (3.5),
    // so a size pop is what makes the cue register even when the added tint is relatively small.
    private const float DODGE_POP_SCALE = 0.12f;
    // Latched while the size pop is applied, so it is undone exactly once when the dodge ends.
    private bool dodgePopApplied = false;
    private float DAMAGED_FLASH_INTENSITY = 0.4f;
    private static int DAMAGED_FLASH_SCALE_FRAMES = 2;
    private static int DEFAULT_FRAMES_TO_FLASH_DAMAGED = (PbPrimitivesOverride.Instance.getUnderlying().DefaultFramesToShowDamaged >> DAMAGED_FLASH_SCALE_FRAMES);
    private static int DEFAULT_FRAMES_TO_SHOW_DAMAGED_REDUCTION = (PbPrimitivesOverride.Instance.getUnderlying().DefaultFramesToShowDamaged - DEFAULT_FRAMES_TO_FLASH_DAMAGED);

    public static ImmutableDictionary<uint, Color> ELE_DAMAGED_COLOR = ImmutableDictionary.Create<uint, Color>()
       .Add(PbPrimitivesOverride.Instance.getUnderlying().Elets.None, Color.white)
       .Add(PbPrimitivesOverride.Instance.getUnderlying().Elets.Fire, new Color(191 / 255f, 5 / 255f, 0 / 255f))
       .Add(PbPrimitivesOverride.Instance.getUnderlying().Elets.Thunder, new Color(191 / 255f, 171 / 255f, 43 / 255f))
       ;

    private bool hasIdle1Charging = false;
    private bool hasWalkingCharging = false;
    private bool hasOnWallCharging = false;
    private bool hasInAirIdleCharging = false;
    private bool hasCrouchCharging = false;

    // [NEGATIVE "LoopingChStates"] First post-impact "framesInNewState" of the state being played, see "updateAnimUnderlying".
    // -1 means "not in the post-impact phase".
    private int impactAnchorRdf = -1;

    // [AIM] Optional per-species aim child driven by "CharacterDownsync.aiming_q", see "syncAimingArm".
    // "AimingPivot" sits on the shoulder joint in character local space; rotating it aims the art around the
    // joint. The rest arm's pivot is authored on the shoulder (child at local zero), while the appended attack
    // frames carry the character asset's canvas pivot and hang off the shoulder by "aimingArmEmbeddedLocalPos".
    private Transform aimingPivot = null;
    private SpriteRenderer aimingArmSr = null;
    private bool aimingArmTried = false;
    // Rest pose, and the per-body-frame sprites appended to the character .aseprite that let the arm play the same
    // animation its body does (the authored arm frames carry the shot's recoil dip).
    private Sprite aimingArmRest = null;
    private Dictionary<string, Sprite> aimingArmFrames = null;
    private Vector2 aimingArmEmbeddedLocalPos = Vector2.zero;
    private Transform teamCueTransform = null;
    private SpriteRenderer teamCueSr = null;
    private SpriteRenderer teamRimSr = null;
    private Material teamRimMaterial = null;
    private bool teamRimConfigured = false;
    private bool showTeamGroundMarker = false;
    private bool teamCuesEnabled = true;
    private uint appliedTeamCueId = uint.MaxValue;
    private float appliedTeamCueRadius = -1f;
    private const float TEAM_RIM_TEXELS = 1.0f;
    private static Shader teamRimShader = null;
    // "HeadQuater1.aseprite" is addressed as "HeadQuarter1" in CharacterConfig, so accept both spellings.
    private static readonly HashSet<string> GROUND_MARKER_SPECIES = new HashSet<string> {
        "DefenseTower1",
        "HeadQuater1",
        "HeadQuarter1",
    };
    /*
    [AIM] Species whose arm attack frames are appended to their character .aseprite as untagged frames after the
    body frames. The body frame "Frame_<bodyStart..bodyEnd>" maps to the appended sprite "Frame_<armStart + offset>",
    which uses the asset's canvas pivot (bottom-centre) instead of the shoulder pivot, so the renderer is offset by
    "localPosition" while such a frame is shown to put the shoulder back on "AimingPivot".
    */
    private struct AimArmEmbeddedFrames {
        public int bodyFrameStart;
        public int bodyFrameEnd;
        public int armFrameStart;
        public Vector2 localPosition;
    }
    private static readonly Dictionary<string, AimArmEmbeddedFrames> AIM_ARM_EMBEDDED_FRAMES = new Dictionary<string, AimArmEmbeddedFrames> {
        // BlackShooter2: "Frame_14".."Frame_32" (Atk1/WalkingAtk1) -> "Frame_144".."Frame_162". The arm frames were
        // baked with the shoulder at canvas (102, 15) while the asset pivot is canvas (102.5, 0).
        { "BlackShooter2", new AimArmEmbeddedFrames {
            bodyFrameStart = 14,
            bodyFrameEnd = 32,
            armFrameStart = 144,
            localPosition = new Vector2(0.5f / PbPrimitivesOverride.DEFAULT_PIXELS_PER_UNIT, -15f / PbPrimitivesOverride.DEFAULT_PIXELS_PER_UNIT),
        } },
    };
    /*
    [AIM] Species that own a "JoltChPrefabs/<SpeciesName>Arm" Sprite addressable, mapped to the height of their
    pivot joint in world units above the feet. Both values match the muzzle the engine rotates its bullet offset
    around, so the art and the emitted round leave from the same point: 15 px at BlackShooter2's shoulder, and the
    36 px "DefenseTower1Beam1Hit1" muzzle above the tower's feet. A species absent here never builds the child.
    */
    private static readonly Dictionary<string, float> AIM_ARM_PIVOT_Y = new Dictionary<string, float> {
        { "BlackShooter2", 0.46875f },
        { "DefenseTower1", 36f / PbPrimitivesOverride.DEFAULT_PIXELS_PER_UNIT },
    };
    private const float AIM_PIVOT_X = 0.0f;

    /// <summary>
    /// True once the character can no longer act: either the HP is gone (the corpse still plays "Atked1"/"InAirAtked1" for
    /// a few RDFs before "Dying" begins) or the death animation has started.
    /// </summary>
    private static readonly HashSet<ulong> retiredDeadNpcUds = new HashSet<ulong>();

    /// <summary>
    /// NPCs never revive, so once a body has been seen dead its aim arm and its ray stay retired even if a later frame
    /// still carries it alive. Cleared per battle, because NPC ids -- and therefore their user data -- are reused by the
    /// next battle.
    /// </summary>
    public static void markNpcDead(ulong npcUd) {
        if (0 != npcUd) retiredDeadNpcUds.Add(npcUd);
    }

    public static bool isRetiredDeadNpc(ulong npcUd) {
        return 0 != npcUd && retiredDeadNpcUds.Contains(npcUd);
    }

    public static void clearRetiredDeadNpcs() {
        retiredDeadNpcUds.Clear();
    }

    public static bool isDeadOrDying(CharacterDownsync chd) {
        return null != chd && (0 >= chd.Hp || Dying == chd.ChState);
    }

    public void ApplyTeamCue(uint bulletTeamId, in CharacterConfig chConfig, bool cuesEnabled) {
        if (!lazyInit()) return;
        teamCuesEnabled = cuesEnabled;
        if (!teamCuesEnabled) {
            if (null != teamCueSr) teamCueSr.enabled = false;
            if (null != teamRimSr) teamRimSr.enabled = false;
            return;
        }
        if (null == teamCueSr) createTeamCue();
        showTeamGroundMarker = GROUND_MARKER_SPECIES.Contains(chConfig.SpeciesName);
        teamCueSr.enabled = showTeamGroundMarker;
        uint effTeamId = bulletTeamId <= 4u ? bulletTeamId : 0u;
        if (appliedTeamCueId != effTeamId) {
            appliedTeamCueId = effTeamId;
            teamCueSr.sprite = TeamPalette.GetGroundMarkerSprite(effTeamId);
            if (null != teamRimMaterial) teamRimMaterial.SetColor("_OutlineColor", TeamPalette.GetColor(effTeamId));
        }
        if (!teamRimConfigured) teamRimConfigured = configureTeamRim();
        float spriteHalfWidth = null != spr && null != spr.sprite ? spr.sprite.bounds.extents.x : 0f;
        float ringRadius = Mathf.Clamp(
            Mathf.Max(chConfig.CapsuleRadius * 1.35f + 0.18f, spriteHalfWidth * 0.62f),
            0.36f, 1.60f);
        float markerScale = ringRadius / TeamPalette.GROUND_MARKER_RING_RADIUS;
        if (!Mathf.Approximately(appliedTeamCueRadius, markerScale)) {
            appliedTeamCueRadius = markerScale;
            teamCueTransform.localScale = new Vector3(markerScale, markerScale, 1f);
        }
        teamCueTransform.localPosition = new Vector3(0f, 0.03f, 0f);
    }

    private void createTeamCue() {
        var cueGo = new GameObject("TeamGroundMarker");
        teamCueTransform = cueGo.transform;
        teamCueTransform.SetParent(transform, false);
        teamCueSr = cueGo.AddComponent<SpriteRenderer>();
        teamCueSr.sortingLayerName = "Character";
        teamCueSr.sortingOrder = null != spr ? spr.sortingOrder - 2 : -1;
        teamCueSr.color = Color.white;

        if (null != spr) {
            if (null == teamRimShader) teamRimShader = Resources.Load<Shader>("Shaders/TeamInnerOutline");
            if (null == teamRimShader) {
                Debug.LogWarning("[JoltCharacterAnimController] TeamInnerOutline shader is missing; team rim disabled.");
            } else {
                var rimGo = new GameObject("TeamRimOverlay");
                rimGo.transform.SetParent(transform, false);
                teamRimSr = rimGo.AddComponent<SpriteRenderer>();
                teamRimSr.sortingLayerName = spr.sortingLayerName;
                teamRimSr.sortingOrder = spr.sortingOrder + 1;
                teamRimSr.color = Color.white;
                teamRimMaterial = new Material(teamRimShader) {
                    name = "TeamInnerOutline (Instance)",
                    hideFlags = HideFlags.HideAndDontSave,
                };
                teamRimMaterial.SetFloat("_OutlineWidth", TEAM_RIM_TEXELS);
                teamRimSr.sharedMaterial = teamRimMaterial;
            }
        }
    }

    private bool configureTeamRim() {
        if (null == teamRimSr || null == teamRimMaterial || null == spr || null == spr.sprite) return false;
        Sprite sprite = spr.sprite;
        Texture texture = sprite.texture;
        if (null == texture) return false;
        Rect textureRect = sprite.textureRect;
        teamRimMaterial.SetVector("_SpriteUVRect", new Vector4(
            textureRect.xMin / texture.width,
            textureRect.yMin / texture.height,
            textureRect.width / texture.width,
            textureRect.height / texture.height));
        teamRimMaterial.SetVector("_SpriteTexelSize", new Vector4(1f / texture.width, 1f / texture.height, texture.width, texture.height));
        teamRimSr.sprite = sprite;
        teamRimSr.flipX = spr.flipX;
        teamRimSr.flipY = spr.flipY;
        return true;
    }

    private void syncTeamCueVisibility(in CharacterDownsync rdfCharacter, in CharacterState newCharacterState) {
        if (null == teamCueSr) return;
        if (!teamCuesEnabled) {
            teamCueSr.enabled = false;
            if (null != teamRimSr) teamRimSr.enabled = false;
            return;
        }
        if (isDeadOrDying(rdfCharacter) || isRetiredDeadNpc(GetUd())) {
            teamCueSr.enabled = false;
            if (null != teamRimSr) teamRimSr.enabled = false;
            return;
        }
        teamCueSr.enabled = showTeamGroundMarker;
        float alpha = Dimmed == newCharacterState ? 0.35f : 1f;
        teamCueSr.color = new Color(1f, 1f, 1f, alpha);
        if (null != teamRimSr) {
            teamRimSr.enabled = true;
            if (null != teamRimMaterial) {
                Color rimColor = TeamPalette.GetColor(appliedTeamCueId);
                rimColor.a = alpha;
                teamRimMaterial.SetColor("_OutlineColor", rimColor);
            }
        }
    }

    // The Animator assigns the body frame after Update, so the rim overlay must follow it in LateUpdate.
    private void LateUpdate() {
        if (null == teamRimSr || null == spr) return;
        if (!teamRimConfigured || teamRimSr.sprite != spr.sprite) teamRimConfigured = configureTeamRim();
        teamRimSr.flipX = spr.flipX;
        teamRimSr.flipY = spr.flipY;
    }

    private void OnDestroy() {
        if (null != teamRimMaterial) {
            Destroy(teamRimMaterial);
            teamRimMaterial = null;
        }
    }

    private void syncAimingArm(in CharacterConfig chConfig, in CharacterDownsync chd) {
        // The optional aim arm is 2D sprite artwork; a 3D character has no such child.
        if (is3dCharacter) return;
        if (!aimingArmTried) {
            aimingArmTried = true;
            if (AIM_ARM_PIVOT_Y.TryGetValue(chConfig.SpeciesName, out float pivotY)) {
                createAimingArm(chConfig.SpeciesName, pivotY);
            }
        }
        if (null == aimingPivot) return;
        // [AIM] The death animation is the body's own: the separate arm would otherwise keep hanging at its last angle.
        // "Hp" is checked too because a corpse spends a few RDFs in "Atked1"/"InAirAtked1" before "Dying" starts.
        bool dying = isDeadOrDying(chd) || isRetiredDeadNpc(GetUd());
        if (aimingPivot.gameObject.activeSelf == dying) {
            aimingPivot.gameObject.SetActive(!dying);
        }
        if (dying) return;
        // [AIM] The pivot sits on the rotation joint and only the arm ROTATES with the aim, which keeps it attached to
        // the torso. The parent mirrors with scale.x = -1 when facing left, so under a flipped parent a local angle "a"
        // renders as world direction (-cos a, sin a); the X negation below compensates. The ray's start is snapped to
        // this arm's muzzle by the map controller (see "TryGetAimingMuzzleWorld").
        Vector3 facingDir = facingQ * Vector3.right;
        Quaternion aimingQ = new Quaternion(chd.AimingQX, chd.AimingQY, chd.AimingQZ, chd.AimingQW);
        Vector3 worldAimDir = 0 != chd.LockingOnUd ? aimingQ * facingDir : facingDir;
        bool facingLeft = 0 > facingDir.x;
        float localAngle = Mathf.Atan2(worldAimDir.y, facingLeft ? -worldAimDir.x : worldAimDir.x) * Mathf.Rad2Deg;
        aimingPivot.localRotation = Quaternion.Euler(0f, 0f, localAngle);
        aimingPivot.localScale = Vector3.one;
        if (null != aimingArmSr) aimingArmSr.flipX = false;
    }

    /*
    Builds the aim child the first time a species that has one appears. The sprite is optional artwork: while it is
    still being drawn an absent "JoltChPrefabs/<SpeciesName>Arm" is a normal state, so the lookup asks the catalog
    first -- "LoadResourceLocationsAsync" returns an empty list for an unknown key, whereas "LoadAssetAsync" logs an
    "InvalidKeyException" from inside the ResourceManager, outside any try/catch at this call site. Without a sprite
    the synced "aiming_q" is simply not drawn.
    */
    private void createAimingArm(string speciesName, float pivotY) {
        var address = $"JoltChPrefabs/{speciesName}Arm";
        Sprite armSprite = null;
        try {
            var locations = UnityEngine.AddressableAssets.Addressables.LoadResourceLocationsAsync(address).WaitForCompletion();
            if (null != locations && 0 < locations.Count) {
                armSprite = UnityEngine.AddressableAssets.Addressables.LoadAssetAsync<Sprite>(address).WaitForCompletion();
            }
        } catch (System.Exception ex) {
            UnityEngine.Debug.LogWarning($"[JoltCharacterAnimController] failed to load \"{address}\": {ex.Message}; {speciesName} aims without a sprite.");
        }
        if (null == armSprite) return;
        aimingArmRest = armSprite;
        loadAimingArmFrames(speciesName);
        var pivotGo = new GameObject("AimingPivot");
        aimingPivot = pivotGo.transform;
        aimingPivot.SetParent(transform, false);
        aimingPivot.localPosition = new Vector3(AIM_PIVOT_X, pivotY, 0f);
        var armGo = new GameObject("AimingArm");
        armGo.transform.SetParent(aimingPivot, false);
        armGo.transform.localPosition = Vector3.zero;
        aimingArmSr = armGo.AddComponent<SpriteRenderer>();
        aimingArmSr.sprite = armSprite;
        aimingArmSr.color = Color.white;
        if (null != spr) { aimingArmSr.sortingLayerName = "Character"; aimingArmSr.sortingOrder = spr.sortingOrder + 2; }
    }

    /*
    Optional per-frame arm artwork. Species in "AIM_ARM_EMBEDDED_FRAMES" have their arm attack frames imported inside the
    character .aseprite, so the sprites are loaded from the character asset ("JoltChPrefabs/<SpeciesName>") and the
    appended "Frame_<n>" sprites are matched to the body "Frame_<n>" sprites they belong to. Absent artwork leaves the
    single rest sprite in place.
    */
    private void loadAimingArmFrames(string speciesName) {
        if (!AIM_ARM_EMBEDDED_FRAMES.TryGetValue(speciesName, out var embedded)) return;
        var address = $"JoltChPrefabs/{speciesName}";
        try {
            var locations = UnityEngine.AddressableAssets.Addressables.LoadResourceLocationsAsync(address).WaitForCompletion();
            if (null == locations || 0 == locations.Count) return;
            // An array request surfaces every sprite in the character asset: the body frames plus the appended arm frames.
            var sprites = UnityEngine.AddressableAssets.Addressables.LoadAssetAsync<Sprite[]>(address).WaitForCompletion();
            if (null == sprites) return;
            var byName = new Dictionary<string, Sprite>();
            foreach (var sprite in sprites) {
                if (null != sprite) byName[sprite.name] = sprite;
            }
            var table = new Dictionary<string, Sprite>();
            int armCount = embedded.bodyFrameEnd - embedded.bodyFrameStart + 1;
            for (int i = 0; i < armCount; ++i) {
                var armName = $"Frame_{embedded.armFrameStart + i}";
                if (byName.TryGetValue(armName, out var armSprite)) table[$"Frame_{embedded.bodyFrameStart + i}"] = armSprite;
            }
            if (0 < table.Count) {
                aimingArmFrames = table;
                aimingArmEmbeddedLocalPos = embedded.localPosition;
            }
        } catch (System.Exception ex) {
            UnityEngine.Debug.LogWarning($"[JoltCharacterAnimController] failed to load appended arm frames from \"{address}\": {ex.Message}; {speciesName} keeps the single-pose arm.");
        }
    }

    private void applyAimingArmFrame() {
        if (null == aimingArmSr || null == aimingArmFrames) return;
        Sprite want = aimingArmRest;
        bool embeddedFrame = false;
        if (null != spr && null != spr.sprite && aimingArmFrames.TryGetValue(spr.sprite.name, out var frame)) {
            want = frame;
            embeddedFrame = true;
        }
        if (null != want && aimingArmSr.sprite != want) aimingArmSr.sprite = want;
        // The appended arm frames carry the character asset's canvas pivot (bottom-centre), not the shoulder; move the
        // renderer so the shoulder stays on "AimingPivot". The rest sprite's pivot is already the shoulder.
        var localPos = embeddedFrame ? aimingArmEmbeddedLocalPos : Vector2.zero;
        aimingArmSr.transform.localPosition = new Vector3(localPos.x, localPos.y, 0f);
    }

    // Muzzle tip in the arm sprite's pivot-relative pixel space: (17, -1) px for the 29x19 "BlackShooter2Arm".
    private const float AIM_MUZZLE_OFFSET_PX_X = 17f, AIM_MUZZLE_OFFSET_PX_Y = -1f;

    /// <summary>
    /// World position of the aiming arm's muzzle, used by the map controller to snap the engine-emitted aiming ray's
    /// START point onto the arm (the engine rotates its bullet offset around the feet, not the shoulder, so the two
    /// drift apart whenever the aim is angled). Returns false when this character has no aiming arm.
    /// </summary>
    public bool TryGetAimingMuzzleWorld(out Vector3 muzzle) {
        muzzle = Vector3.zero;
        if (null == aimingArmSr || null == aimingPivot || null == aimingArmSr.sprite) return false;
        var arm = aimingArmSr.sprite;
        float ppu = 0 < arm.pixelsPerUnit ? arm.pixelsPerUnit : 32f;
        // The renderer origin moves with the active sprite's pivot (rest arm: shoulder; appended frames: canvas
        // bottom-centre), so the muzzle is taken from the shoulder pivot transform instead.
        float dxPx = AIM_MUZZLE_OFFSET_PX_X;
        float dyPx = AIM_MUZZLE_OFFSET_PX_Y;
        muzzle = aimingPivot.TransformPoint(new Vector3(dxPx / ppu, dyPx / ppu, 0f));
        return true;
    }

    protected static HashSet<CharacterState> INTERRUPT_WAIVE_SET = new HashSet<CharacterState> {
        Idle1,
        Atk1Charging,
        CrouchAtk1Charging,
        Walking,
        WalkingAtk1Charging,
        InAirWalkingAtk1Charging,
        InAirWalking,
        OnWallIdle1,
        Def1Broken,
    };

    public Material GetMaterial() {
        if (!lazyInit()) return null;
        return material;
    }

    public void SetCrackOpacity(float opacity) {
        if (!lazyInit()) return;
        if (is3dCharacter) {
            if (null == flashMaterials3d) return;
            foreach (var mat in flashMaterials3d) {
                if (null != mat && mat.HasProperty("_CrackOpacity")) mat.SetFloat("_CrackOpacity", opacity);
            }
            return;
        }
        if (null != material && material.HasProperty("_CrackOpacity")) {
            material.SetFloat("_CrackOpacity", opacity);
        }
    }

    protected override bool lazyInit() {
        if (null != lookUpTable && 0 < lookUpTable.Count) return true;
        animator = getMainAnimator();
        if (null == animator) { UnityEngine.Debug.LogError($"[DIAG] lazyInit: no Animator on '{name}'"); return false; }
        if (null == animator.runtimeAnimatorController) { UnityEngine.Debug.LogError($"[DIAG] lazyInit: Animator has NO controller on '{name}'"); return false; }
        spr = GetComponent<SpriteRenderer>();
        if (null == spr) {
            var smr = GetComponentInChildren<SkinnedMeshRenderer>(true);
            if (null == smr) { UnityEngine.Debug.LogError($"[DIAG] lazyInit: no SpriteRenderer or SkinnedMeshRenderer on '{name}'"); return false; }
            is3dCharacter = true;
            baseVisualScale3d = this.gameObject.transform.localScale;
            var renderers = GetComponentsInChildren<Renderer>(true);
            var flashMats = new List<Material>();
            foreach (var rend in renderers) {
                if (null == rend) continue;
                rend.sortingLayerName = "Character";
                // "materials" returns per-renderer instances, so flashing this character never touches another one.
                foreach (var mat in rend.materials) {
                    if (null != mat) flashMats.Add(mat);
                }
            }
            if (0 == flashMats.Count) { UnityEngine.Debug.LogError($"[DIAG] lazyInit: no materials on 3D renderers of '{name}'"); return false; }
            flashMaterials3d = flashMats.ToArray();
            material = flashMaterials3d[0];
        } else {
            if (null != sprDefaultMaterial) {
                spr.material = sprDefaultMaterial; // [WARNING] This assignment creates a copy of the material for the current SpriteRenderer, thus independent from other SpriteRenderers when being updated.
            }
            material = spr.material;
            spr.sortingLayerName = "Character";
        }
        lookUpTable = new Dictionary<CharacterState, AnimationClip>();
        foreach (AnimationClip clip in animator.runtimeAnimatorController.animationClips) {
            CharacterState chState;
            Enum.TryParse(clip.name, out chState);
            switch (chState) {
                case Atk1Charging:
                    hasIdle1Charging = true;
                    break;
                case WalkingAtk1Charging:
                    hasWalkingCharging = true;
                    break;
                case OnWallAtk1Charging:
                    hasOnWallCharging = true;
                    break;
                case InAirAtk1Charging:
                    hasInAirIdleCharging = true;
                    break;
                case CrouchAtk1Charging:
                    hasCrouchCharging = true;
                    break;
                default:
                    break;
            }
            lookUpTable[chState] = clip;
        }
        if (0 == lookUpTable.Count) {
            var names = "";
            foreach (AnimationClip clip in animator.runtimeAnimatorController.animationClips) names += clip.name + ",";
            UnityEngine.Debug.LogError($"[DIAG] lazyInit: no CharacterState clips on '{name}', clips=[{names}]");
        }
        if (!lookUpTable.ContainsKey(AdhocBomb) && lookUpTable.ContainsKey(Atk1)) {
            lookUpTable[AdhocBomb] = lookUpTable[Atk1];
        }
        if (PbPrimitivesOverride.SPECIES_DEMONFIRESLIME == GetCacheGroupId()
            && lookUpTable.ContainsKey(Atk1) && lookUpTable.ContainsKey(Atk4)) {
            // Cleave moved from Atk1 to Atk6 but keeps the blade clip; the fireball formation now owns
            // Atk1 and uses the cast pose already authored for Atk4 (which still serves CastSpell).
            lookUpTable[Atk6] = lookUpTable[Atk1];
            lookUpTable[Atk1] = lookUpTable[Atk4];
        }
        return true;
    }

    protected override bool updateAnimUnderlying(in int rdfId, in CharacterDownsync rdfCharacter, in CharacterState newCharacterState, in CharacterConfig chConfig, in int framesInNewState) {
        syncTeamCueVisibility(rdfCharacter, newCharacterState);
        if (!updateAnimCore(rdfId, rdfCharacter, newCharacterState, chConfig, framesInNewState)) return false;
        applyAimingArmFrame(); // after the body clip is played, so the arm never trails the body by a frame
        return true;
    }

    /*
    Applies the hit/dodge flash to the active renderer. The 2D path keeps using the SpriteRenderer's material; the 3D
    path sets the same shader properties on every per-instance render material of the rigged mesh.
    */
    private void applyFlash(in float flashIntensity, in bool eleDamageFlash, in Color flashColor) {
        float effectiveFlashIntensity = flashIntensity * flashColor.a;
        if (is3dCharacter) {
            if (null == flashMaterials3d) return;
            foreach (var mat in flashMaterials3d) {
                if (null == mat) continue;
                mat.SetFloat(MATERIAL_REF_FLASH_INTENSITY, effectiveFlashIntensity);
                mat.SetFloat("_EleDamageFlash", eleDamageFlash ? 1f : 0f);
                mat.SetColor("_FlashColor", flashColor);
            }
            return;
        }
        material.SetFloat(MATERIAL_REF_FLASH_INTENSITY, effectiveFlashIntensity);
        material.SetInt("_EleDamageFlash", eleDamageFlash ? 1 : 0);
        material.SetColor("_FlashColor", flashColor);
    }

    private bool updateAnimCore(in int rdfId, in CharacterDownsync rdfCharacter, in CharacterState newCharacterState, in CharacterConfig chConfig, in int framesInNewState) {
        // [WARNING] Being frozen might invoke this function with "newCharacterState != rdfCharacter.ChState" 

        // As this function might be called after many frames of a rollback, it's possible that the playing animation was predicted, different from "prevRdfCharacter.CharacterState" but same as "newCharacterState". More granular checks are needed to determine whether we should interrupt the playing animation.
        facingQ.Set(rdfCharacter.QX, rdfCharacter.QY, rdfCharacter.QZ, rdfCharacter.QW);
        syncAimingArm(chConfig, rdfCharacter);
        // A 2D sprite derives a left/right sign from the facing quaternion and mirrors itself. The rigged 3D model
        // takes the quaternion directly as a yaw about the vertical axis (identity or turn-back), so it needs no
        // facing calculation and must not be mirrored.
        Vector3 chdFacing = Vector3.right;
        if (is3dCharacter) {
            float leanDeg = 0f;
            if (PbPrimitivesOverride.SPECIES_ACROBAT1 == rdfCharacter.SpeciesId
                && (Atk1 == newCharacterState || WalkingAtk1 == newCharacterState)) {
                float rampIn = Mathf.Clamp01(framesInNewState / (float)ACROBAT1_ATK1_LEAN_RAMP_RDF);
                float rampOut = Mathf.Clamp01(rdfCharacter.FramesToRecover / (float)ACROBAT1_ATK1_LEAN_SETTLE_RDF);
                leanDeg = ACROBAT1_ATK1_FORWARD_LEAN_DEG * Mathf.SmoothStep(0f, 1f, Mathf.Min(rampIn, rampOut));
            }
            Quaternion leanQ = (0f < leanDeg ? Quaternion.Euler(0f, 0f, -leanDeg) : Quaternion.identity);
            this.gameObject.transform.localRotation = facingQ * leanQ;
            if (null != teamCueTransform) teamCueTransform.localRotation = Quaternion.Inverse(leanQ);
            scaleHolder.Set(baseVisualScale3d.x, baseVisualScale3d.y, baseVisualScale3d.z);
            this.gameObject.transform.localScale = scaleHolder;
        } else {
            chdFacing = facingQ * Vector3.right;
            if (0 > chdFacing.x) {
                scaleHolder.Set(-1.0f, 1.0f, this.gameObject.transform.localScale.z);
                this.gameObject.transform.localScale = scaleHolder;
            } else if (0 < chdFacing.x) {
                scaleHolder.Set(+1.0f, 1.0f, this.gameObject.transform.localScale.z);
                this.gameObject.transform.localScale = scaleHolder;
            }

            if (OnWallIdle1 == newCharacterState || OnWallAtk1 == newCharacterState) {
                if (0 < chdFacing.x) {
                    scaleHolder.Set(-1.0f, 1.0f, this.gameObject.transform.localScale.z);
                    this.gameObject.transform.localScale = scaleHolder;
                } else {
                    scaleHolder.Set(+1.0f, 1.0f, this.gameObject.transform.localScale.z);
                    this.gameObject.transform.localScale = scaleHolder;
                }
            }
        }

        float flashIntensity = 0;
        var remainingFramesToFlash = (rdfCharacter.DamagedHintRdfCountdown > DEFAULT_FRAMES_TO_SHOW_DAMAGED_REDUCTION) ? (rdfCharacter.DamagedHintRdfCountdown - DEFAULT_FRAMES_TO_SHOW_DAMAGED_REDUCTION) : 0; // Such that the rate of remaining frame reduction is the same as BATTLE_DYNAMICS_FPS
        var frameIdxToPlayDef1Atked = (PbPrimitivesOverride.Instance.getUnderlying().DefaultFramesToShowDamaged - rdfCharacter.DamagedHintRdfCountdown);
        if (0 > frameIdxToPlayDef1Atked) frameIdxToPlayDef1Atked = 0;
        var midway = (DEFAULT_FRAMES_TO_FLASH_DAMAGED >> 1);
        if (remainingFramesToFlash >= midway) {
            flashIntensity = DAMAGED_FLASH_INTENSITY * (DEFAULT_FRAMES_TO_FLASH_DAMAGED - remainingFramesToFlash) / midway;
        } else {
            flashIntensity = DAMAGED_FLASH_INTENSITY * remainingFramesToFlash / midway;
        }
        bool dodgeFlashActive = false;
        if (0 < rdfCharacter.FramesToOmitSoftPushback && rdfCharacter.FramesToOmitSoftPushback == rdfCharacter.FramesInvincible && 0 < chConfig.DodgedFramesInvincible) {
            float dodgeProgress = 1f - Mathf.Clamp01((float)rdfCharacter.FramesToOmitSoftPushback / chConfig.DodgedFramesInvincible);
            float dodgeRampIn = Mathf.SmoothStep(0f, 1f, Mathf.Clamp01(dodgeProgress / DODGE_FLASH_RAMP));
            float dodgeRampOut = 1f - Mathf.SmoothStep(0f, 1f, Mathf.Clamp01((dodgeProgress - (1f - DODGE_FLASH_RAMP)) / DODGE_FLASH_RAMP));
            float dodgeFlashIntensity = DODGE_FLASH_INTENSITY * Mathf.Min(dodgeRampIn, dodgeRampOut);
            if (dodgeFlashIntensity > flashIntensity) {
                flashIntensity = dodgeFlashIntensity;
                dodgeFlashActive = true;
                // Size pop, applied AFTER the facing block above so it overrides that block's "+-1,1" scale while keeping its sign.
                float popSign = (0 > chdFacing.x ? -1f : 1f);
                float popMagnitude = 1f + DODGE_POP_SCALE * (dodgeFlashIntensity / DODGE_FLASH_INTENSITY);
                if (is3dCharacter) {
                    scaleHolder.Set(baseVisualScale3d.x * popMagnitude, baseVisualScale3d.y * popMagnitude, baseVisualScale3d.z);
                } else {
                    scaleHolder.Set(popSign * popMagnitude, popMagnitude, this.gameObject.transform.localScale.z);
                }
                this.gameObject.transform.localScale = scaleHolder;
                dodgePopApplied = true;
            } else if (dodgePopApplied) {
                /* [WARNING] The facing block above only rewrites the scale when "chdFacing.x" is non-zero, so the pop must be undone explicitly
                or it would stick for a character whose facing lands exactly on 0. */
                float resetSign = (0 > chdFacing.x ? -1f : 1f);
                if (is3dCharacter) {
                    scaleHolder.Set(baseVisualScale3d.x, baseVisualScale3d.y, baseVisualScale3d.z);
                } else {
                    scaleHolder.Set(resetSign, 1f, this.gameObject.transform.localScale.z);
                }
                this.gameObject.transform.localScale = scaleHolder;
                dodgePopApplied = false;
            }
        }
        var primitivesForFlash = PbPrimitivesOverride.Instance.getUnderlying();
        var flashColor = dodgeFlashActive ? DODGE_FLASH_COLOR : ELE_DAMAGED_COLOR[primitivesForFlash.Elets.None];
        bool eleDamageFlash = false;
        if (0 < flashIntensity && !dodgeFlashActive) {
            if (primitivesForFlash.Elets.Fire == rdfCharacter.DamagedElementalAttrs) {
                eleDamageFlash = true;
                flashColor = ELE_DAMAGED_COLOR[primitivesForFlash.Elets.Fire];
            } else if (primitivesForFlash.Elets.Thunder == rdfCharacter.DamagedElementalAttrs) {
                eleDamageFlash = true;
                flashColor = ELE_DAMAGED_COLOR[primitivesForFlash.Elets.Thunder];
            }
        }
        applyFlash(flashIntensity, eleDamageFlash, flashColor);
        /*
        [WARNING] "CharacterState.TurnAround" no longer exists in "serializable_data.proto" -- a 2D sprite cannot be correct for it.

        A turn-around tag has to be scrubbed by "how far has the character rotated", but the rotation is carried only by "facingQ", which is an
        ORIENTATION (a position on the yaw circle), not a rotation HISTORY -- "q" for 75 degrees is bit-identical whether the character is on its
        way from "+x" to "-x" or is already on its way back to "+x" (e.g. reversing at 170 degrees). No amount of algebra over "facingQ" recovers
        that sign; even the engine has to break the exact-90-degrees tie with the input direction instead (see "BaseBattleCollisionFilter::clampChdQ").
        Guessing a start side per sprite would at best mirror the wrong half of the clip, at worst show the character rotating backwards, and only a
        3D model could express the intermediate attitudes faithfully -- hence a character that actually turns is left playing "Walking"/"InAirWalking"
        (already mirrored by "chdFacing.x" below). This is also why "CharacterConfig.has_turn_around_anim" was deleted rather than merely ignored.
        */
        var effNewChState = newCharacterState;
        if (chConfig.HasBtnBCharging && PbPrimitivesOverride.Instance.getUnderlying().BtnBHoldingRdfCntThreshold2 <= rdfCharacter.BtnBHoldingRdfCnt) {
            switch (newCharacterState) {
                case Idle1:
                    if (hasIdle1Charging) {
                        effNewChState = Atk1Charging;
                    }
                    break;
                case Walking:
                    if (hasWalkingCharging) {
                        effNewChState = WalkingAtk1Charging;
                    }
                    break;
                case InAirIdle1NoJump:
                case InAirIdle1ByJump:
                case InAirIdle1BySlipJump:
                    if (hasInAirIdleCharging) {
                        effNewChState = InAirAtk1Charging;
                    }
                    break;
                case InAirIdle2ByJump:
                case InAirIdle1ByWallJump:
                    if (hasInAirIdleCharging && framesInNewState >= chConfig.TrailingRdfChargeableChStates[(int)newCharacterState]) {
                        effNewChState = InAirAtk1Charging;
                    }
                    break;
                case OnWallIdle1:
                    if (hasOnWallCharging) {
                        effNewChState = OnWallAtk1Charging;
                    }
                    break;
                case CrouchIdle1:
                    if (hasCrouchCharging) {
                        effNewChState = CrouchAtk1Charging;
                    }
                    break;
                default:
                    break;
            }
        } else {
            if (InAirIdle1BySlipJump == newCharacterState) {
                effNewChState = InAirIdle1ByJump;
            }
        }

        if (0 < rdfCharacter.Def1BrokenRdfCountdown) {
            effNewChState = Def1Broken;
            //Debug.Log($"@currRdfId={rdfId}, ud={GetUd()} playing framesInNewState={framesInNewState} and newCharacterState={newCharacterState}/effNewChState={effNewChState}, def1BrokenRdfCountdown={rdfCharacter.Def1BrokenRdfCountdown}");
        }

        int targetClipIdx = 0; // We have only 1 frame anim playing at any time
        var curClip = animator.GetCurrentAnimatorClipInfo(TARGET_LAYER)[targetClipIdx].clip;
        var playingAnimName = curClip.name;
        bool isSharedOneShotFallback = false;
        if ((Def1Broken == effNewChState || BlownUp1 == effNewChState || LayDown1 == effNewChState || GetUp1 == effNewChState) && !lookUpTable.ContainsKey(effNewChState)) {
            effNewChState = InAirAtked1; // Fallback
            isSharedOneShotFallback = true;
        }
        if (InAirAtked1 == effNewChState && !lookUpTable.ContainsKey(effNewChState)) {
            effNewChState = Atked1; // Fallback
        }
        if (InAirIdle1NoJump == effNewChState && !lookUpTable.ContainsKey(effNewChState)) {
            effNewChState = InAirIdle1ByJump; // Fallback for species that only ship the post-jump air idle (e.g. "Wolf1")
        }
        if (!lookUpTable.ContainsKey(effNewChState)) {
            //Debug.LogWarning(chConfig.SpeciesName + " does not have effNewChState = " + effNewChState + "@FramesInChState=" + framesInNewState);
            effNewChState = Idle1; // Ultimate Fallback
        }
        var targetClip = lookUpTable[effNewChState];

        /*
        A species without dedicated knocked-down clips maps BlownUp1, LayDown1 and GetUp1 to the
        same Atked1 clip. Seeking it again for each state restarts the reaction, so let an already
        playing one-shot clip continue and hold its last frame for the rest of the chain.
        */
        if (isSharedOneShotFallback && !targetClip.isLooping && playingAnimName.Equals(targetClip.name)) {
            return true;
        }

        /*
        [NEGATIVE "LoopingChStates"] A NEGATIVE value means: cycle the FIRST (|value|) RDFs of the clip for as long as the state
        keeps going, then -- once an IMPACT truncates the state -- play the REST of the clip once, so the "commit" part is not skipped.

        The engine stamps "frames_in_ch_state" past "MagicRdfCntInfinite" when "WallImpactMeleeCollision"/"GroundImpactMeleeCollision"
        truncates a state (see "BaseBattle::postStepSingleChdStateCorrection"), which is the phase switch this needs; before that the
        value is just the elapsed time. This is for charge/held states whose duration is bounded by the world (e.g. a retreat that ends
        on a wall) instead of by the clip, where a plain non-looping state would freeze on its last frame for an arbitrary time.

        [WARNING] The impact stamp is "active_frames + startup_frames" (i.e. 65535 + startup for an infinite active phase), NOT a
        constant, hence the anchor below: using "framesInNewState - MagicRdfCntInfinite" directly would start the commit part
        "startup_frames" too late.
        */
        int loopCfg;
        if (null != chConfig.LoopingChStates && chConfig.LoopingChStates.TryGetValue(((int)effNewChState), out loopCfg) && 0 > loopCfg) {
            var loopPrefixRdf = -loopCfg;
            var primitives = PbPrimitivesOverride.Instance.getUnderlying();
            var totRdfCnt = (primitives.BattleDynamicsFps * targetClip.length);
            bool impactTruncated = (framesInNewState >= primitives.MagicRdfCntInfinite);
            float frameIdxInAnim;
            if (impactTruncated) {
                if (0 > impactAnchorRdf) {
                    impactAnchorRdf = framesInNewState;
                }
                frameIdxInAnim = (loopPrefixRdf + (framesInNewState - impactAnchorRdf));
                if (Atk7 == effNewChState && totRdfCnt <= frameIdxInAnim) {
                    AnimationClip idleClip;
                    if (null != lookUpTable && lookUpTable.TryGetValue(Idle1, out idleClip) && null != idleClip && 0f < idleClip.length) {
                        float idleNormTime = (Time.time % idleClip.length) / idleClip.length;
                        animator.Play(idleClip.name, TARGET_LAYER, idleNormTime);
                        return true;
                    }
                }
            } else {
                impactAnchorRdf = -1;
                frameIdxInAnim = (framesInNewState % loopPrefixRdf);
            }
            float normalizedTime = (frameIdxInAnim / totRdfCnt);
            if (1.0f < normalizedTime) {
                normalizedTime = 1.0f;
            }
            animator.Play(targetClip.name, TARGET_LAYER, normalizedTime);
            return true;
        }
        /*
        if (BlownUp1 == newCharacterState || LayDown1 == newCharacterState || GetUp1 == newCharacterState) {
            Debug.Log($"@currRdfId={rdfId}, ud={GetUd()} playing framesInNewState={framesInNewState} and newCharacterState={newCharacterState}/effNewChState={effNewChState} while playingAnimName={playingAnimName}");
        }
        */
        if (null == chConfig.LoopingChStates || !chConfig.LoopingChStates.ContainsKey(((int)effNewChState))) {
            if (playingAnimName.Equals(targetClip.name) && INTERRUPT_WAIVE_SET.Contains(effNewChState)) {
                return true;
            }

            var frameIdxInAnim = (Def1Atked1 == newCharacterState ? frameIdxToPlayDef1Atked : framesInNewState);
            var estimatedSecondsInAnim = PbPrimitivesOverride.Instance.getUnderlying().EstimatedSecondsPerRdf * frameIdxInAnim;
            float normalizedTime = (estimatedSecondsInAnim / targetClip.length); // TODO: Anyway to avoid using division here?
            if (1.0f < normalizedTime) {
                normalizedTime = 1.0f;
            }
            animator.Play(targetClip.name, TARGET_LAYER, normalizedTime);
        } else {
            var primitives = PbPrimitivesOverride.Instance.getUnderlying();
            var totRdfCnt = (primitives.BattleDynamicsFps * targetClip.length);
            int animLoopingRdfOffset = chConfig.LoopingChStates[((int)effNewChState)];
            if (animLoopingRdfOffset <= 0 && framesInNewState >= primitives.MagicRdfCntInfinite) {
                /*
                [WARNING] Held states (idle/walking/...) carry the engine's "MagicRdfCntInfinite" stamp in
                "frames_in_ch_state" instead of an elapsed frame count, so a frame-count-derived phase is CONSTANT
                (e.g. 65535 % 30 / 30 = 0.5) and the clip sits on one frame forever -- which reads as a frozen
                animation. Such states are purely visual loops, so drive the phase from wall clock instead.
                */
                float normTime;
                if (0f < targetClip.length) {
                    normTime = (Time.time % targetClip.length) / targetClip.length;
                } else {
                    normTime = 0f;
                }
                animator.Play(targetClip.name, TARGET_LAYER, normTime);
                return true;
            }
            var frameIdxInAnim = framesInNewState;
            if (frameIdxInAnim > animLoopingRdfOffset) {
                var frameIdxInAnimFloat = animLoopingRdfOffset + ((frameIdxInAnim - animLoopingRdfOffset) % (totRdfCnt - animLoopingRdfOffset));
                float normalizedTime = (frameIdxInAnimFloat / totRdfCnt); // TODO: Anyway to avoid using division here?
                if (1.0f < normalizedTime) {
                    normalizedTime = 1.0f;
                }
                animator.Play(targetClip.name, TARGET_LAYER, normalizedTime);
            } else {
                float normalizedTime = (frameIdxInAnim / totRdfCnt); // TODO: Anyway to avoid using division here?
                if (1.0f < normalizedTime) {
                    normalizedTime = 1.0f;
                }
                animator.Play(targetClip.name, TARGET_LAYER, normalizedTime);
            }
        }

        return true;
    }
}
