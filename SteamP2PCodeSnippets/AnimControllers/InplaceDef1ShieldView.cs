using UnityEngine;

/// <summary>
/// World-space Def1 guard badge for the floating HP bar ("JoltInplaceHpBar.prefab"): the same cue the boss heading
/// shows, drawn with SpriteRenderers because the in-place bar lives in the map, not on the HUD canvas.
///
/// The bar is a SpriteRenderer prefab, so the UGUI "LiquidShieldMeter" (which needs a Canvas, Mask and its FX shader)
/// cannot be reused directly. Instead the fill art is pre-masked into eleven quota steps ("Def1Shield_Fill00"..
/// "Def1Shield_Fill10") from the existing LiquidShield sprites, the gold/ember frames and the standby symbol are
/// drawn on top, and the node picks a fill step from the same "Def1ShieldCue" state the boss bar uses.
/// </summary>
public class InplaceDef1ShieldView : MonoBehaviour {
    public const float SHIELD_SIZE_WORLD = 0.28f;

    private const string RESOURCE_DIR = "UI/zmlxdg/BattleHUD/LiquidShield/";
    private const string FRAME_RES = RESOURCE_DIR + "LiquidShield_Frame";
    private const string FRAME_BROKEN_RES = RESOURCE_DIR + "LiquidShield_FrameBroken";
    private const string STANDBY_RES = RESOURCE_DIR + "Def1Shield_Standby";
    private const string FILL_RES_PREFIX = RESOURCE_DIR + "Def1Shield_Fill";
    private const int FILL_STEPS = 10; // steps 00 .. 10 inclusive

    // A 128 px sprite at 100 PPU is 1.28 world units at localScale 1; the shield is shown 0.28 world units tall.
    private const float SPRITE_SCALE = SHIELD_SIZE_WORLD / 1.28f;

    private static bool spritesLoaded;
    private static bool spritesMissing;
    private static Sprite frameSprite;
    private static Sprite frameBrokenSprite;
    private static Sprite standbySprite;
    private static Sprite[] fillSprites;

    private SpriteRenderer fillRenderer;
    private SpriteRenderer frameRenderer;
    private SpriteRenderer frameBrokenRenderer;
    private SpriteRenderer standbyRenderer;
    private bool built;

    /// <summary>
    /// Creates the four sprite layers under this object and copies the sorting layer/order context from the bar's
    /// holder renderer ("HpHolder", order 1): the fill draws at holder+1 and the frame/symbol at holder+2.
    /// </summary>
    public void Initialize(SpriteRenderer sortingReference) {
        if (built || null == sortingReference) return;
        if (!loadSpritesOnce()) return;

        transform.localScale = Vector3.one * SPRITE_SCALE;
        int layerId = sortingReference.sortingLayerID;
        int order = sortingReference.sortingOrder;
        fillRenderer = createRenderer("Fill", fillSprites[0], layerId, order + 1);
        frameRenderer = createRenderer("Frame", frameSprite, layerId, order + 2);
        frameBrokenRenderer = createRenderer("FrameBroken", frameBrokenSprite, layerId, order + 2);
        standbyRenderer = createRenderer("Standby", standbySprite, layerId, order + 2);
        standbyRenderer.enabled = false;
        frameBrokenRenderer.enabled = false;
        built = true;
        Hide();
    }

    /// <summary>Hides the whole badge (non-Def1 species, dead, or a disabled bar).</summary>
    public void Hide() {
        if (gameObject.activeSelf) gameObject.SetActive(false);
    }

    /// <summary>
    /// Applies one resolved cue and places the badge to the right of the bar. "localX" is the shield centre in the
    /// bar node's local space; the badge is vertically centred on the bar.
    /// </summary>
    public void SetCue(in Def1ShieldVisualState cue, float localX) {
        if (Def1ShieldVisual.Hidden == cue.Visual || !built) {
            Hide();
            return;
        }
        if (!gameObject.activeSelf) gameObject.SetActive(true);
        transform.localPosition = new Vector3(localX, 0f, 0f);

        if (Def1ShieldVisual.Standby == cue.Visual) {
            fillRenderer.enabled = false;
            frameRenderer.enabled = false;
            frameBrokenRenderer.enabled = false;
            standbyRenderer.enabled = true;
            return;
        }

        standbyRenderer.enabled = false;
        fillRenderer.enabled = true;
        frameRenderer.enabled = !cue.Broken;
        frameBrokenRenderer.enabled = cue.Broken;
        fillRenderer.sprite = fillSprites[cue.Broken ? 0 : fillStepFor(cue)];
    }

    /// <summary>Maps remaining/capacity onto the nearest pre-baked fill step.</summary>
    private static int fillStepFor(in Def1ShieldVisualState cue) {
        if (0 >= cue.Capacity) return 0;
        float ratio = Mathf.Clamp01((float)cue.Remaining / cue.Capacity);
        return Mathf.Clamp(Mathf.RoundToInt(ratio * FILL_STEPS), 0, FILL_STEPS);
    }

    private SpriteRenderer createRenderer(string layerName, Sprite sprite, int sortingLayerId, int sortingOrder) {
        var go = new GameObject(layerName);
        go.transform.SetParent(transform, false);
        go.transform.localPosition = Vector3.zero;
        go.transform.localRotation = Quaternion.identity;
        go.transform.localScale = Vector3.one;
        var sr = go.AddComponent<SpriteRenderer>();
        sr.sprite = sprite;
        sr.sortingLayerID = sortingLayerId;
        sr.sortingOrder = sortingOrder;
        sr.color = Color.white;
        return sr;
    }

    private static bool loadSpritesOnce() {
        if (spritesLoaded) return true;
        if (spritesMissing) return false;
        frameSprite = loadSprite(FRAME_RES);
        frameBrokenSprite = loadSprite(FRAME_BROKEN_RES);
        standbySprite = loadSprite(STANDBY_RES);
        fillSprites = new Sprite[FILL_STEPS + 1];
        bool allPresent = null != frameSprite && null != frameBrokenSprite && null != standbySprite;
        for (int i = 0; i <= FILL_STEPS; i++) {
            fillSprites[i] = loadSprite(FILL_RES_PREFIX + i.ToString("00"));
            if (null == fillSprites[i]) allPresent = false;
        }
        if (!allPresent) {
            spritesMissing = true;
            Debug.LogWarning("InplaceDef1ShieldView: missing Def1 shield sprites under Resources/" + RESOURCE_DIR);
            return false;
        }
        spritesLoaded = true;
        return true;
    }

    private static Sprite loadSprite(string path) {
        var sprite = Resources.Load<Sprite>(path);
        if (null != sprite) return sprite;
        // Also tolerate a default Texture import so a missing importer tweak cannot blank the badge.
        var texture = Resources.Load<Texture2D>(path);
        if (null == texture) return null;
        return Sprite.Create(texture, new Rect(0, 0, texture.width, texture.height), new Vector2(0.5f, 0.5f), 100f);
    }
}
