using JoltCSharp;
using jtshared;
using UnityEngine;
using static JoltCSharp.PbPrimitivesOverride;

public class JoltInplaceHpBarAnimController : AbstractCacheableAnimNode<CharacterDownsync, CharacterState, CharacterConfig, uint> {

    protected Vector2 newSizeHolder = new Vector2();

    protected const int HP_PER_SECTION = 100;
    protected float HP_PER_SECTION_F = (float)HP_PER_SECTION;

    protected float DEFAULT_HP100_WIDTH = 32.0f / DEFAULT_PIXELS_PER_UNIT;
    protected float DEFAULT_HP100_HEIGHT = 5.0f / DEFAULT_PIXELS_PER_UNIT;
    protected float DEFAULT_HOLDER_PADDING = 5.0f / DEFAULT_PIXELS_PER_UNIT;

    protected static Color[] hpColors = new Color[] {
        new Color(0x77 / 255f, 0xE9 / 255f, 0x35 / 255f),
        new Color(0x25 / 255f, 0x56 / 255f, 0x26 / 255f),
        new Color(0x4f / 255f, 0x57 / 255f, 0x18 / 255f),
        new Color(0x93 / 255f, 0x90 / 255f, 0x25 / 255f),
        new Color(0x8f / 255f, 0xC4 / 255f, 0x62 / 255f),
        new Color(0xf0 / 255f, 0xA6 / 255f, 0x08 / 255f),
        new Color(0x6E / 255f, 0xC2 / 255f, 0xBD / 255f),
    };

    public JoltInplaceHpBarAnimController() {
        SetUd(PbPrimitivesOverride.Instance.getUnderlying().TerminatingCharacterId);
        SetCacheGroupId(PbPrimitivesOverride.Instance.getUnderlying().ChSpecies.None);
    }

    public SpriteRenderer hpFiller;
    public SpriteRenderer overflowHpFiller;
    public SpriteRenderer hpHolder;

    private const float DEF1_SHIELD_GAP_WORLD = 0.06f;
    private InplaceDef1ShieldView def1ShieldView;

    public void updateHpByValsAndCaps(int hp, int hpCap) {
        float newHolderWidth = (HP_PER_SECTION >= hpCap ? DEFAULT_HP100_WIDTH * (hpCap / HP_PER_SECTION_F) : DEFAULT_HP100_WIDTH);
        newSizeHolder.Set(newHolderWidth, DEFAULT_HP100_HEIGHT);
        hpFiller.size = newSizeHolder;
        newSizeHolder.Set(newHolderWidth + DEFAULT_HOLDER_PADDING, DEFAULT_HP100_HEIGHT);
        hpHolder.size = newSizeHolder;

        float newOverflowFillerWidth = (HP_PER_SECTION >= hpCap ? 0 : DEFAULT_HP100_WIDTH);
        newSizeHolder.Set(newOverflowFillerWidth, DEFAULT_HP100_HEIGHT);
        overflowHpFiller.size = newSizeHolder;

        if (HP_PER_SECTION >= hp) {
            int baseHpSectionIdx = 0;
            var baseColor = hpColors[baseHpSectionIdx];

            float hpNewScaleX = (float)hp / (HP_PER_SECTION < hpCap ? HP_PER_SECTION : hpCap);
            scaleHolder.Set(hpNewScaleX, hpFiller.transform.localScale.y, hpFiller.transform.localScale.z);

            hpFiller.transform.localScale = scaleHolder;
            hpFiller.color = baseColor;

            newSizeHolder.Set(0, DEFAULT_HP100_HEIGHT);
            overflowHpFiller.size = newSizeHolder;
        } else {
            int overwhelmedHpSectionIdx = (hp / HP_PER_SECTION);
            // [WARNING] "hpColors" only has a handful of entries: a high-HP character (e.g. a boss with 900 HP)
            // would index past its end every frame (IndexOutOfRangeException in "updateAnimUnderlying").
            if (overwhelmedHpSectionIdx >= hpColors.Length) {
                overwhelmedHpSectionIdx = hpColors.Length - 1;
            }
            var overwhelmedColor = hpColors[overwhelmedHpSectionIdx];

            int baseHpSectionIdx = overwhelmedHpSectionIdx - 1;
            var baseColor = hpColors[baseHpSectionIdx];

            scaleHolder.Set(1.0f, hpFiller.transform.localScale.y, hpFiller.transform.localScale.z);
            hpFiller.transform.localScale = scaleHolder;
            hpFiller.color = baseColor;

            int overwhelmedHp = hp - (overwhelmedHpSectionIdx * HP_PER_SECTION);
            float overwhelmedHpNewScaleX = (float)overwhelmedHp / HP_PER_SECTION_F;
            scaleHolder.Set(overwhelmedHpNewScaleX, overflowHpFiller.transform.localScale.y, overflowHpFiller.transform.localScale.z);
            overflowHpFiller.transform.localScale = scaleHolder;
            overflowHpFiller.color = overwhelmedColor;
        }
    }

    protected override bool updateAnimUnderlying(in int rdfId, in CharacterDownsync rdfCharacter, in CharacterState newCharacterState, in CharacterConfig chConfig, in int framesInNewState) {
        updateHpByValsAndCaps(rdfCharacter.Hp, AttrPowerupUtil.EffectiveMaxHp(chConfig, rdfCharacter));
        updateDef1Shield(in rdfCharacter, in chConfig, in newCharacterState);
        return true;
    }

    /// <summary>
    /// Keeps the Def1 guard badge beside the bar in sync with the same "Def1ShieldCue" the boss heading uses: the
    /// liquid meter while the guard is up (AlwaysDef1, or HasDef1 in Def1) and the standby symbol while a HasDef1
    /// species is not in Def1. A badge object is created only for Def1-capable species once they take damage.
    /// </summary>
    private void updateDef1Shield(in CharacterDownsync rdfCharacter, in CharacterConfig chConfig, in CharacterState chState) {
        if (!Def1ShieldCue.ShowsOnSpecies(chConfig.HasDef1, chConfig.AlwaysDef1)) {
            if (null != def1ShieldView) def1ShieldView.Hide();
            return;
        }
        var cue = Def1ShieldCue.Resolve(
            chConfig.HasDef1,
            chConfig.AlwaysDef1,
            (int)chState,
            CharacterState.Dying == rdfCharacter.ChState,
            rdfCharacter.Hp,
            (int)rdfCharacter.RemainingDef1Quota,
            (int)chConfig.DefaultDef1Quota,
            rdfCharacter.Def1BrokenRdfCountdown,
            chConfig.DefaultDef1BrokenFramesToRecover
        );
        if (Def1ShieldVisual.Hidden == cue.Visual || null == hpHolder) {
            if (null != def1ShieldView) def1ShieldView.Hide();
            return;
        }
        if (null == def1ShieldView) {
            var shieldGo = new GameObject("Def1Shield");
            shieldGo.transform.SetParent(transform, false);
            def1ShieldView = shieldGo.AddComponent<InplaceDef1ShieldView>();
            def1ShieldView.Initialize(hpHolder);
        }
        // Anchor on the holder's real right edge so the badge clears the bar at any max-HP length; the badge is
        // centred on the bar's vertical middle (the holder sits at local y = 0 in the prefab).
        float holderRightWorld = hpHolder.bounds.max.x;
        Vector3 holderRightLocal = transform.InverseTransformPoint(new Vector3(holderRightWorld, transform.position.y, transform.position.z));
        float shieldCenterX = holderRightLocal.x + DEF1_SHIELD_GAP_WORLD + InplaceDef1ShieldView.SHIELD_SIZE_WORLD * 0.5f;
        def1ShieldView.SetCue(cue, shieldCenterX);
    }

    protected override bool lazyInit() {
        // All should be handled in prefab binding.
        return true;
    }
}
