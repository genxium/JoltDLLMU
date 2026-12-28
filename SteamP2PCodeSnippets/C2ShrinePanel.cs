using System;
using System.Collections;
using Assets.Scripts.Story;
using jtshared;
using TMPro;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.InputSystem;
using UnityEngine.UI;

/// <summary>Runtime id shared by the C# panel/controllers; matches TRT_REFLECTING_POOL in native "PbConsts.h".</summary>
public static class ReflectingPoolConsts {
    public const uint Trt = 10;
    /// <summary>StoryMode timeout; the modal pauses the simulation, so this only runs after the card is dismissed.</summary>
    public const int StoryOpenTimeoutSeconds = 60;
}

/// <summary>
/// C2 Reflecting Pool catalogue: effect bits, prices and display copy shared with the controllers. Story mode offers
/// the wish once per telling; the Arena rehearsal offers one free wish per round. In both modes the authoritative
/// open/done window lives in the shop Trigger's fields on RenderFrame (see "stepReflectingPoolTriggerState").
/// </summary>
public static class C2ShrineCatalog {
    public const int SuperCharge = 0;
    public const int MaxHp = 1;
    public const int HpSmall = 2;

    public static readonly int[] Costs = { 4, 3, 2 };
    public static readonly ulong[] Bits = {
        AttrPowerupUtil.SuperChargePlus1,
        AttrPowerupUtil.MaxHpPlus20,
        AttrPowerupUtil.HpSmallHealPlus10,
    };

    public static string TitleKey(int index) {
        switch (index) {
            case SuperCharge: return "POOL.UPGRADE.SPARK.NAME";
            case MaxHp: return "POOL.UPGRADE.REFLECTION.NAME";
            default: return "POOL.UPGRADE.WARMTH.NAME";
        }
    }

    public static string DetailKey(int index) {
        switch (index) {
            case SuperCharge: return "POOL.UPGRADE.SPARK.DETAIL";
            case MaxHp: return "POOL.UPGRADE.REFLECTION.DETAIL";
            default: return "POOL.UPGRADE.WARMTH.DETAIL";
        }
    }

    public static string Title(int index) {
        return StoryLocalizer.Resolve(TitleKey(index), Language.EnUs);
    }

    public static string Detail(int index) {
        return StoryLocalizer.Resolve(DetailKey(index), Language.EnUs);
    }

    public static string Title(int index, in Language language) {
        return StoryLocalizer.Resolve(TitleKey(index), language);
    }

    public static string Detail(int index, in Language language) {
        return StoryLocalizer.Resolve(DetailKey(index), language);
    }
}

/// <summary>Selection visuals for one runtime-built wish row (the AbstractSingleSelectCell handles pointer clicks).</summary>
public class C2ShrineOptionCell : AbstractSingleSelectGroup.AbstractSingleSelectCell {
    public Image background;
    public Color baseTint = Color.white;
    private bool highlightedCard;
    private bool selected;

    public void SetVisualState(bool highlighted, Color tint) {
        highlightedCard = highlighted;
        baseTint = tint;
        Apply();
    }

    private void Apply() {
        if (null == background) return;
        SettingsUiStyle.applyCard(background, highlightedCard || selected, true);
        if (baseTint != Color.white) {
            // Keep the nine-slice fallback card colour when the sprites are unavailable, and apply the disabled tint on top.
            Color cardColor = background.color;
            background.color = new Color(cardColor.r * baseTint.r, cardColor.g * baseTint.g,
                cardColor.b * baseTint.b, cardColor.a * baseTint.a);
        }
    }

    protected override void highlightAsSelected() {
        selected = true;
        Apply();
    }

    protected override void dimAsUnselected() {
        selected = false;
        Apply();
    }
}

/// <summary>
/// Keyboard/gamepad navigation list for the wish rows, inheriting the shared AbstractSingleSelectGroup behaviour
/// (NavigateUp/Down + Confirm/Cancel from the familiar menu bindings). Unavailable rows are skipped.
/// </summary>
public class C2ShrineSelectGroup : AbstractSingleSelectGroup {
    private Func<int, bool> selectableGetter;

    public void Setup(C2ShrineOptionCell[] optionCells, Func<int, bool> theSelectableGetter,
                      PostConfirmedCallbackT confirmCb, PostCursorMovedCallbackT cursorCb) {
        selectableGetter = theSelectableGetter;
        cells = optionCells;
        SetCallbacks(confirmCb, cursorCb);
        initSelectedIndicesForCells();
    }

    public void SetSelectEnabled(bool val) {
        toggleUIInteractability(val);
    }

    public int GetSelectedIdx() {
        return selectedIdx;
    }

    public void SelectIndex(int idx) {
        if (!currentSelectGroupEnabled || null == cells || idx < 0 || idx >= cells.Length) return;
        if (null != selectableGetter && !selectableGetter(idx)) return;
        if (idx == selectedIdx) {
            cells[idx].SetSelected(true);
            return;
        }
        onCellSelected(idx, false);
    }

    public void SelectFirstSelectable() {
        if (null == cells || 0 == cells.Length) return;
        for (int i = 0; i < cells.Length; i++) {
            if (null != selectableGetter && !selectableGetter(i)) continue;
            onCellSelected(i, false);
            return;
        }
        if (0 <= selectedIdx && selectedIdx < cells.Length) {
            cells[selectedIdx].SetSelected(true);
        }
    }

    protected override int moveSelection(int delta) {
        if (!currentSelectGroupEnabled || null == cells || 0 == cells.Length) return selectedIdx;
        int n = cells.Length;
        int start = (0 <= selectedIdx && selectedIdx < n) ? selectedIdx : -1;
        for (int step = 1; step <= n; step++) {
            int idx = start < 0
                ? (step - 1)
                : (((start + delta * step) % n) + n) % n;
            if (null != selectableGetter && !selectableGetter(idx)) continue;
            onCellSelected(idx, false);
            return idx;
        }
        return selectedIdx;
    }

    protected override void onConfirmed() {
        if (!currentSelectGroupEnabled) return;
        if (null != selectableGetter && !selectableGetter(selectedIdx)) return;
        base.onConfirmed();
    }
}

/// <summary>
/// Reflecting Pool card. Inherits AbstractSingleSelectPanel so menu navigation, Confirm/Cancel, isolated input and
/// UI interactability follow the game's familiar keybindings. Story mode uses the All Settings parchment backdrop
/// (pause + modal); Arena mode uses a compact top-left parchment card with no dim/pause (the simulation keeps running).
/// The panel is only a projection of the Trigger window: opening/closing and purchase effects are resolved natively
/// from the normal input command, so rollback/rejoin never needs popup state. A forced-confirmed zero input is a
/// native no-op, so it neither closes an already-open window nor consumes the pending choice: the card stays until
/// choice/cancel, or until the trigger timeout in Arena (Story pauses stepping while the card is open). Only an IFD
/// carrying the open request or a submitted choice/cancel can be lost.
/// </summary>
public class ReflectingPoolPanel : AbstractSingleSelectGroup.AbstractSingleSelectPanel {
    private static readonly Color BadgeColor = SettingsUiStyle.TextDarkColor;
    private static readonly Color BadgeColorDim = SettingsUiStyle.TextMutedColor;

    private TMP_FontAsset font;
    private Language language;
    private bool isCjk;
    private bool freeRehearsal;
    private Sprite coinSprite;
    private Func<uint> pendingCoinsGetter;
    private Func<uint> bankedCoinsGetter;
    private Func<int, bool> optionOwnedGetter;
    private Func<int, bool> purchaseCallback;
    private Func<bool> superUpgradeAvailableGetter;
    private Action<bool> closeCallback;

    private C2ShrineOptionCell[] rowCells;
    private Image[] rowBackgrounds;
    private Image[] rowBadgeBackgrounds;
    private Image[] rowCoinIcons;
    private TMP_Text[] rowBadgeLabels;
    private TMP_Text[] rowTitles;
    private TMP_Text[] rowDetails;
    private TMP_Text[] rowPrices;
    private TMP_Text hintText;
    private CanvasGroup poolPanelGroup;
    private RectTransform poolPanelRt;
    private Image poolDimImage;
    private C2ShrineSelectGroup optionGroup;

    private int purchasedIndex = -1;
    private bool closed = false;
    private bool built = false;
    private bool purchaseCloseStarted = false;
    private const float PURCHASE_CLOSE_SECONDS = 1.0f;
    private const float PURCHASE_CLOSE_PEAK_SCALE = 1.07f;
    private const float PURCHASE_CLOSE_UP_SECONDS = 0.24f;

    public bool IsDismissing => closed;

    protected override bool useIsolatedInput => true;

    public void Show(bool theFreeRehearsal, TMP_FontAsset fontAsset, Sprite coinIconSprite,
                     Func<uint> pendingCoinsGetter, Func<uint> bankedCoinsGetter,
                     Func<int, bool> optionOwnedGetter,
                     Func<int, bool> purchaseCallback, Func<bool> superUpgradeAvailableGetter,
                     Action<bool> closeCallback) {
        this.freeRehearsal = theFreeRehearsal;
        this.language = PlayerSettingsManager.Instance.GetLanguage();
        this.isCjk = Language.EnUs != language;
        this.font = null != fontAsset ? fontAsset : TMP_Settings.defaultFontAsset;
        this.coinSprite = null != coinIconSprite ? coinIconSprite : FallbackCoinSprite();
        if (isCjk) {
            var cjkFont = Resources.Load<TMP_FontAsset>("Fonts & Materials/VonwaonBitmap16");
            if (null != cjkFont) this.font = cjkFont;
            else Debug.LogWarning("[ReflectingPool] \"Fonts & Materials/VonwaonBitmap16\" not found; Chinese copy may show missing glyphs.");
        }
        this.pendingCoinsGetter = pendingCoinsGetter;
        this.bankedCoinsGetter = bankedCoinsGetter;
        this.optionOwnedGetter = optionOwnedGetter;
        this.purchaseCallback = purchaseCallback;
        this.superUpgradeAvailableGetter = superUpgradeAvailableGetter;
        this.closeCallback = closeCallback;
        purchasedIndex = -1;
        closed = false;

        // Both Story and Arena use the same control scheme: mouse, 1/2/3, arrow keys, D-pad up/down or right stick
        // up/down select; Enter or Start/D-pad right confirms; Esc or Select/D-pad left cancels. W/S/A/D and the left
        // stick stay free for gameplay, which keeps running while Arena's card is open. Arrow keys are reserved system
        // controls and cannot be bound to any action. Story pauses the simulation while the card is open.
        inputActionAsset = Resources.Load<InputActionAsset>("InputActions/ReflectingPoolPanel");
        if (null == inputActionAsset) {
            Debug.LogError("[ReflectingPool] Resources/InputActions/ReflectingPoolPanel.inputactions missing; keyboard/gamepad menu navigation will not work.");
        }

        EnsureBuilt();
        Refresh();
    }

    protected override void Start() {
        currentSelectPanelEnabled = true;
        base.Start();
        ToggleUIInteractability(true);
        if (null != optionGroup) optionGroup.SelectFirstSelectable();
    }

    protected override void defaultActionDispatcher(InputAction.CallbackContext context) {
        if (InputActionPhase.Performed != context.phase) return;
        switch (context.action.name) {
            case "NavigateUp":
                if (!closed) moveSelection(-1);
                return;
            case "NavigateDown":
                if (!closed) moveSelection(+1);
                return;
            case "Pick0":
                SelectOptionByNumber(0);
                return;
            case "Pick1":
                SelectOptionByNumber(1);
                return;
            case "Pick2":
                SelectOptionByNumber(2);
                return;
        }
        base.defaultActionDispatcher(context);
    }

    // W/S/A/D (mirrored into the shared MenuNavigation from movement) and the left stick must never move the wish
    // selection in either mode. The base class still loads MenuNavigation, so suppress its Up/Down callbacks
    // unconditionally; the isolated asset drives selection from the arrow keys, D-pad/right stick and 1-2-3.
    protected override void onMenuNavigateUp() {
    }

    protected override void onMenuNavigateDown() {
    }

    private void SelectOptionByNumber(int idx) {
        if (closed || null == optionGroup) return;
        optionGroup.SelectIndex(idx);
    }

    public override void OnCancel(BaseEventData eventData) {
        RequestCancel();
    }

    private void RequestCancel() {
        if (closed) return;
        closed = true;
        if (null != uiSoundSource) uiSoundSource.PlayCancel();
        disableAllInteraction();
        invokeClose(false);
    }

    private void OnOptionConfirmed() {
        if (closed || purchasedIndex >= 0 || null == optionGroup) return;
        int idx = optionGroup.GetSelectedIdx();
        if (idx < 0 || idx >= 3 || !IsRowSelectable(idx)) return;
        bool ok = null != purchaseCallback && purchaseCallback(idx);
        if (!ok) {
            Refresh();
            return;
        }
        purchasedIndex = idx;
        Refresh();
        beginPurchaseCloseAnimation();
    }

    private bool IsOwned(int i) {
        return null != optionOwnedGetter && optionOwnedGetter(i);
    }

    private bool IsRowSelectable(int i) {
        if (closed || purchasedIndex >= 0 || i < 0 || i >= 3) return false;
        if (IsOwned(i)) return false;
        bool superAvailable = null == superUpgradeAvailableGetter || superUpgradeAvailableGetter();
        if (i == C2ShrineCatalog.SuperCharge && !superAvailable) return false;
        if (freeRehearsal) return true;
        uint pending = null != pendingCoinsGetter ? pendingCoinsGetter() : 0;
        uint banked = null != bankedCoinsGetter ? bankedCoinsGetter() : 0;
        return pending + banked >= (uint)C2ShrineCatalog.Costs[i];
    }

    private void beginPurchaseCloseAnimation() {
        if (purchaseCloseStarted) return;
        purchaseCloseStarted = true;
        closed = true;
        disableAllInteraction();
        Debug.Log($"[ReflectingPool] purchase close tween start (duration={PURCHASE_CLOSE_SECONDS:F2}s, peakScale={PURCHASE_CLOSE_PEAK_SCALE:F2})");
        StartCoroutine(purchaseCloseRoutine());
    }

    private void disableAllInteraction() {
        // Same shutdown path as the shared single-select panels: the subgroup stops accepting input and the standard
        // cancel button collapses (ToggleUIInteractability scales cancelBtn to zero). The extra raycast/cell cleanup
        // below is only for cells whose backgrounds are runtime-built Images rather than authored Selectable cells.
        ToggleUIInteractability(false);
        if (null != poolPanelGroup) {
            poolPanelGroup.interactable = false;
            poolPanelGroup.blocksRaycasts = false;
        }
        if (null != optionGroup) {
            optionGroup.SetSelectEnabled(false);
            for (int i = 0; i < rowCells.Length; i++) {
                if (null != rowCells[i]) rowCells[i].enabled = false;
            }
        }
        for (int i = 0; i < rowCells.Length; i++) {
            if (null != rowBackgrounds[i]) rowBackgrounds[i].raycastTarget = false;
            if (null != rowTitles[i]) rowTitles[i].raycastTarget = false;
            if (null != rowDetails[i]) rowDetails[i].raycastTarget = false;
            if (null != rowPrices[i]) rowPrices[i].raycastTarget = false;
            if (null != rowCoinIcons[i]) rowCoinIcons[i].raycastTarget = false;
        }
        if (null != cancelBtn) {
            cancelBtn.raycastTarget = false;
            cancelBtn.gameObject.SetActive(false);
        }
        if (null != hintText) hintText.gameObject.SetActive(false);
        if (null != EventSystem.current) EventSystem.current.SetSelectedGameObject(null);
        TogglePlayerInput(false);
    }

    private IEnumerator purchaseCloseRoutine() {
        Vector3 baseScale = null != poolPanelRt ? poolPanelRt.localScale : Vector3.one;
        Color baseDim = null != poolDimImage ? poolDimImage.color : Color.clear;
        float elapsed = 0f;
        while (elapsed < PURCHASE_CLOSE_SECONDS) {
            elapsed += Time.unscaledDeltaTime;
            float t = Mathf.Min(elapsed, PURCHASE_CLOSE_SECONDS);
            float scale;
            if (t < PURCHASE_CLOSE_UP_SECONDS) {
                float u = t / PURCHASE_CLOSE_UP_SECONDS;
                scale = 1f + (PURCHASE_CLOSE_PEAK_SCALE - 1f) * EaseOutCubic(u);
            } else {
                float u = (t - PURCHASE_CLOSE_UP_SECONDS) / (PURCHASE_CLOSE_SECONDS - PURCHASE_CLOSE_UP_SECONDS);
                scale = PURCHASE_CLOSE_PEAK_SCALE * (1f - EaseInOutCubic(u));
            }
            if (null != poolPanelRt) poolPanelRt.localScale = baseScale * scale;
            if (null != poolDimImage) {
                Color c = baseDim;
                c.a = baseDim.a * (1f - t / PURCHASE_CLOSE_SECONDS);
                poolDimImage.color = c;
            }
            yield return null;
        }
        if (null != poolPanelRt) poolPanelRt.localScale = Vector3.zero;
        Debug.Log($"[ReflectingPool] purchase close tween done in {elapsed:F3}s (target {PURCHASE_CLOSE_SECONDS:F2}s)");
        invokeClose(true);
    }

    private static float EaseOutCubic(float u) {
        float f = 1f - u;
        return 1f - f * f * f;
    }

    private static float EaseInOutCubic(float u) {
        return u < 0.5f ? 4f * u * u * u : 1f - Mathf.Pow(-2f * u + 2f, 3f) * 0.5f;
    }

    private void invokeClose(bool purchased) {
        var cb = closeCallback;
        closeCallback = null;
        if (null != cb) cb.Invoke(purchased);
    }

    private void EnsureBuilt() {
        if (built) return;
        built = true;

        var canvas = gameObject.AddComponent<Canvas>();
        canvas.renderMode = RenderMode.ScreenSpaceOverlay;
        canvas.sortingOrder = 5000;
        var scaler = gameObject.AddComponent<CanvasScaler>();
        scaler.uiScaleMode = CanvasScaler.ScaleMode.ScaleWithScreenSize;
        scaler.referenceResolution = new Vector2(1920f, 1080f);
        scaler.screenMatchMode = CanvasScaler.ScreenMatchMode.MatchWidthOrHeight;
        scaler.matchWidthOrHeight = 0.5f;
        gameObject.AddComponent<GraphicRaycaster>();

        bool compact = freeRehearsal;
        if (!compact) {
            var dimGo = new GameObject("Backdrop", typeof(RectTransform), typeof(Image));
            dimGo.transform.SetParent(transform, false);
            var dimRt = dimGo.GetComponent<RectTransform>();
            dimRt.anchorMin = Vector2.zero;
            dimRt.anchorMax = Vector2.one;
            dimRt.offsetMin = Vector2.zero;
            dimRt.offsetMax = Vector2.zero;
            var dim = dimGo.GetComponent<Image>();
            // Full-screen warm parchment, matching All Settings; the card rows carry their own cream contrast.
            dim.color = SettingsUiStyle.BackdropColor;
            dim.raycastTarget = true;
            poolDimImage = dim;
        }

        var panelGo = new GameObject("Panel", typeof(RectTransform), typeof(Image));
        panelGo.transform.SetParent(transform, false);
        var panelRt = panelGo.GetComponent<RectTransform>();
        poolPanelRt = panelRt;
        poolPanelGroup = panelGo.AddComponent<CanvasGroup>();
        var panelImg = panelGo.GetComponent<Image>();
        // Story paints the backdrop behind a transparent layout root; Arena's compact card is the parchment panel itself.
        panelImg.color = compact ? SettingsUiStyle.BackdropColor : new Color(0f, 0f, 0f, 0f);
        panelImg.raycastTarget = true;

        if (compact) {
            panelRt.anchorMin = new Vector2(0f, 1f);
            panelRt.anchorMax = new Vector2(0f, 1f);
            panelRt.pivot = new Vector2(0f, 1f);
            panelRt.anchoredPosition = new Vector2(16f, -16f);
            panelRt.sizeDelta = new Vector2(440f, 410f);
        } else {
            panelRt.anchorMin = new Vector2(0.5f, 0.5f);
            panelRt.anchorMax = new Vector2(0.5f, 0.5f);
            panelRt.pivot = new Vector2(0.5f, 0.5f);
            panelRt.anchoredPosition = new Vector2(0f, -30f);
            panelRt.sizeDelta = new Vector2(960f, 680f);
        }
        float halfH = panelRt.sizeDelta.y * 0.5f;
        float halfW = panelRt.sizeDelta.x * 0.5f;

        float titleY = compact ? halfH - 46f : 276f;
        float subY = compact ? halfH - 80f : 220f;
        MakeText(panelGo.transform, "Title", L("POOL.TITLE"), compact ? (isCjk ? 28f : 30f) : (isCjk ? 40f : 46f), SettingsUiStyle.TextOnBackdropColor,
            TextAlignmentOptions.Center, new Vector2(0f, titleY), new Vector2(panelRt.sizeDelta.x - 80f, compact ? 40f : 62f), FontStyles.Bold);
        MakeText(panelGo.transform, "Subtitle", L("POOL.SUBTITLE"), compact ? 18f : 26f, WithAlpha(SettingsUiStyle.TextOnBackdropColor, 0.86f),
            TextAlignmentOptions.Center, new Vector2(0f, subY), new Vector2(panelRt.sizeDelta.x - 80f, compact ? 26f : 36f), FontStyles.Normal);

        rowBackgrounds = new Image[3];
        rowBadgeBackgrounds = new Image[3];
        rowCoinIcons = new Image[3];
        rowBadgeLabels = new TMP_Text[3];
        rowTitles = new TMP_Text[3];
        rowDetails = new TMP_Text[3];
        rowPrices = new TMP_Text[3];
        rowCells = new C2ShrineOptionCell[3];
        // No footer/explanation row: the three option cells expand vertically to fill the card.
        float[] rowY = compact ? new[] { 64f, -28f, -120f } : new[] { 115f, -47f, -209f };
        float rowW = compact ? 400f : 880f;
        float rowH = compact ? 84f : 146f;

        for (int i = 0; i < 3; i++) {
            int index = i;
            var rowGo = new GameObject("Option" + i, typeof(RectTransform), typeof(Image), typeof(C2ShrineOptionCell));
            rowGo.transform.SetParent(panelGo.transform, false);
            var rt = rowGo.GetComponent<RectTransform>();
            rt.anchorMin = new Vector2(0.5f, 0.5f);
            rt.anchorMax = new Vector2(0.5f, 0.5f);
            rt.pivot = new Vector2(0.5f, 0.5f);
            rt.anchoredPosition = new Vector2(0f, rowY[i]);
            rt.sizeDelta = new Vector2(rowW, rowH);
            var bg = rowGo.GetComponent<Image>();
            SettingsUiStyle.applyCard(bg, false, true);
            rowBackgrounds[i] = bg;
            var cell = rowGo.GetComponent<C2ShrineOptionCell>();
            cell.background = bg;
            rowCells[i] = cell;

            float badgeSize = compact ? 30f : 48f;
            var badgeGo = new GameObject("DigitBadge", typeof(RectTransform), typeof(Image));
            badgeGo.transform.SetParent(rowGo.transform, false);
            var badgeRt = badgeGo.GetComponent<RectTransform>();
            badgeRt.anchorMin = new Vector2(0f, 0.5f);
            badgeRt.anchorMax = new Vector2(0f, 0.5f);
            badgeRt.pivot = new Vector2(0f, 0.5f);
            badgeRt.anchoredPosition = new Vector2(compact ? 12f : 22f, 0f);
            badgeRt.sizeDelta = new Vector2(badgeSize, badgeSize);
            var badgeImg = badgeGo.GetComponent<Image>();
            SettingsUiStyle.applyCard(badgeImg, true, false);
            badgeImg.color = BadgeColor;
            rowBadgeBackgrounds[i] = badgeImg;
            rowBadgeLabels[i] = MakeText(badgeGo.transform, "Digit", (i + 1).ToString(), compact ? 20f : 30f, SettingsUiStyle.TextOnBackdropColor,
                TextAlignmentOptions.Center, Vector2.zero, new Vector2(badgeSize, badgeSize), FontStyles.Bold);

            float tx = compact ? 50f : 84f;
            float ty = compact ? 15f : 34f;
            rowTitles[i] = MakeText(rowGo.transform, "Title", C2ShrineCatalog.Title(i, language), compact ? 24f : 34f, SettingsUiStyle.TextDarkColor,
                TextAlignmentOptions.Left, new Vector2(tx, ty), new Vector2(compact ? 236f : 544f, compact ? 30f : 42f), FontStyles.Bold, 0f, 0.5f);
            rowTitles[i].rectTransform.pivot = new Vector2(0f, 0.5f);
            rowDetails[i] = MakeText(rowGo.transform, "Detail", C2ShrineCatalog.Detail(i, language), compact ? (isCjk ? 20f : 18f) : (isCjk ? 28f : 26f), SettingsUiStyle.TextMutedColor,
                TextAlignmentOptions.Left, new Vector2(tx, compact ? -18f : -32f), new Vector2(compact ? 228f : 584f, compact ? 24f : 38f), FontStyles.Normal, 0f, 0.5f);
            rowDetails[i].rectTransform.pivot = new Vector2(0f, 0.5f);

            var iconGo = new GameObject("CoinIcon", typeof(RectTransform), typeof(Image));
            iconGo.transform.SetParent(rowGo.transform, false);
            var iconRt = iconGo.GetComponent<RectTransform>();
            iconRt.anchorMin = new Vector2(1f, 0.5f);
            iconRt.anchorMax = new Vector2(1f, 0.5f);
            iconRt.pivot = new Vector2(1f, 0.5f);
            iconRt.anchoredPosition = new Vector2(compact ? -16f : -30f, 0f);
            iconRt.sizeDelta = new Vector2(compact ? 24f : 32f, compact ? 24f : 32f);
            var iconImg = iconGo.GetComponent<Image>();
            iconImg.sprite = coinSprite;
            iconImg.color = Color.white;
            iconImg.preserveAspect = true;
            iconImg.raycastTarget = false;
            rowCoinIcons[i] = iconImg;

            rowPrices[i] = MakeText(rowGo.transform, "Price", "", compact ? 26f : 34f, SettingsUiStyle.TextDarkColor,
                TextAlignmentOptions.Right, new Vector2(compact ? -44f : -70f, 0f), new Vector2(compact ? 70f : 110f, compact ? 28f : 38f), FontStyles.Bold, 1f, 0.5f);
            rowPrices[i].rectTransform.pivot = new Vector2(1f, 0.5f);
        }

        hintText = MakeText(panelGo.transform, "Hint", L("POOL.HINT"), compact ? 15f : 21f, WithAlpha(SettingsUiStyle.TextOnBackdropColor, 0.82f),
            TextAlignmentOptions.Center, new Vector2(0f, -halfH + (compact ? 23f : 32f)),
            new Vector2(panelRt.sizeDelta.x - (compact ? 32f : 80f), compact ? 26f : 34f), FontStyles.Normal);
        hintText.enableAutoSizing = true;
        hintText.fontSizeMin = compact ? 10f : 14f;
        hintText.fontSizeMax = compact ? 15f : 21f;

        // The "back" control is the shared single-select cancel button, wired by
        // AbstractSingleSelectPanel.initCancelBtnPointerClickHandler() to OnCancel. It sits in the same top-left
        // corner as All Settings and uses the warm exit button from the settings/menu art (falling back to a cross).
        var cancelGo = new GameObject("CancelBtn", typeof(RectTransform), typeof(CanvasRenderer), typeof(Image));
        cancelGo.layer = gameObject.layer;
        cancelGo.transform.SetParent(panelGo.transform, false);
        var cancelRt = cancelGo.GetComponent<RectTransform>();
        cancelRt.anchorMin = new Vector2(0f, 1f);
        cancelRt.anchorMax = new Vector2(0f, 1f);
        cancelRt.pivot = new Vector2(0f, 1f);
        cancelRt.anchoredPosition = compact ? new Vector2(10f, -10f) : new Vector2(16f, -16f);
        cancelRt.sizeDelta = compact ? new Vector2(48f, 32f) : new Vector2(60f, 40f);
        var cancelImg = cancelGo.GetComponent<Image>();
        cancelImg.sprite = BackButtonSprite();
        cancelImg.color = Color.white;
        cancelImg.raycastTarget = true;
        cancelImg.preserveAspect = true;
        cancelBtn = cancelImg;

        var groupGo = new GameObject("SelectGroup", typeof(RectTransform));
        groupGo.transform.SetParent(transform, false);
        optionGroup = groupGo.AddComponent<C2ShrineSelectGroup>();
        optionGroup.Setup(rowCells, IsRowSelectable, OnOptionConfirmed, null);
        subGroups = new AbstractSingleSelectGroup[] { optionGroup };
    }

    private void Refresh() {
        if (!built) return;
        bool superAvailable = null == superUpgradeAvailableGetter || superUpgradeAvailableGetter();
        for (int i = 0; i < 3; i++) {
            bool owned = IsOwned(i);
            bool bought = purchasedIndex == i || owned;
            bool superMax = C2ShrineCatalog.SuperCharge == i && !superAvailable && purchasedIndex < 0 && !owned;
            bool selectable = IsRowSelectable(i);
            bool dimmed = (purchasedIndex >= 0 || owned) && !bought;
            bool disabled = !bought && (dimmed || !selectable);
            Color cardTint = disabled ? SettingsUiStyle.DisabledCardTint : Color.white;
            rowCells[i].SetVisualState(bought, cardTint);
            rowTitles[i].color = disabled ? SettingsUiStyle.DisabledLabelColor : SettingsUiStyle.TextDarkColor;
            rowDetails[i].color = disabled ? SettingsUiStyle.DisabledLabelColor : SettingsUiStyle.TextMutedColor;
            rowBadgeBackgrounds[i].color = disabled ? BadgeColorDim : BadgeColor;
            rowBadgeLabels[i].color = SettingsUiStyle.TextOnBackdropColor;

            bool showStatus = bought || superMax;
            bool showCoin = !showStatus && !freeRehearsal;
            rowCoinIcons[i].gameObject.SetActive(showCoin);
            if (showCoin) rowCoinIcons[i].color = selectable ? Color.white : new Color(1f, 1f, 1f, 0.35f);
            var priceRt = rowPrices[i].rectTransform;
            if (compactPriceLayout()) {
                priceRt.anchoredPosition = new Vector2(showStatus ? -16f : -44f, 0f);
                priceRt.sizeDelta = new Vector2(showStatus ? 140f : 70f, 28f);
                rowPrices[i].fontSize = showStatus ? 20f : 26f;
            } else {
                priceRt.anchoredPosition = new Vector2(showStatus ? -30f : -70f, 0f);
                priceRt.sizeDelta = new Vector2(showStatus ? 190f : 110f, 38f);
                rowPrices[i].fontSize = showStatus ? 28f : 34f;
            }
            if (bought) {
                rowPrices[i].text = L("POOL.BOUGHT");
                rowPrices[i].color = SettingsUiStyle.TextDarkColor;
            } else if (superMax) {
                rowPrices[i].text = L("POOL.MAX");
                rowPrices[i].color = SettingsUiStyle.TextMutedColor;
            } else if (freeRehearsal) {
                rowPrices[i].text = "";
                rowPrices[i].color = SettingsUiStyle.TextMutedColor;
            } else {
                rowPrices[i].text = C2ShrineCatalog.Costs[i].ToString();
                rowPrices[i].color = selectable ? SettingsUiStyle.TextDarkColor : SettingsUiStyle.DisabledLabelColor;
            }
        }

        // On a confirmed wish only that chosen row remains on screen; the other option buttons and the cancel/back
        // button disappear immediately while the committed close tween plays.
        for (int i = 0; i < rowCells.Length; i++) {
            if (null != rowCells[i]) rowCells[i].gameObject.SetActive(purchasedIndex < 0 || purchasedIndex == i);
        }
        if (null != cancelBtn) cancelBtn.gameObject.SetActive(purchasedIndex < 0 && !closed);
        if (null != hintText) hintText.gameObject.SetActive(purchasedIndex < 0 && !closed);
        if (null != optionGroup && !closed) {
            optionGroup.SetSelectEnabled(true);
            if (optionGroup.GetSelectedIdx() < 0 || !IsRowSelectable(optionGroup.GetSelectedIdx())) {
                optionGroup.SelectFirstSelectable();
            }
        }
    }

    private bool compactPriceLayout() {
        return freeRehearsal;
    }

    private TMP_Text MakeText(Transform parent, string name, string text, float size, Color color,
                              TextAlignmentOptions alignment, Vector2 anchoredPosition, Vector2 sizeDelta,
                              FontStyles style, float anchorX = 0.5f, float anchorY = 0.5f) {
        var go = new GameObject(name, typeof(RectTransform));
        go.transform.SetParent(parent, false);
        var rt = go.GetComponent<RectTransform>();
        rt.anchorMin = new Vector2(anchorX, anchorY);
        rt.anchorMax = new Vector2(anchorX, anchorY);
        rt.pivot = new Vector2(0.5f, 0.5f);
        rt.anchoredPosition = anchoredPosition;
        rt.sizeDelta = sizeDelta;
        var tmp = go.AddComponent<TextMeshProUGUI>();
        tmp.font = font;
        tmp.text = text;
        tmp.fontSize = size;
        tmp.color = color;
        tmp.alignment = alignment;
        tmp.fontStyle = style;
        tmp.raycastTarget = false;
        tmp.enableWordWrapping = false;
        tmp.overflowMode = TextOverflowModes.Overflow;
        return tmp;
    }

    private string L(string key) {
        return StoryLocalizer.Resolve(key, language);
    }

    private string F(string key, params object[] args) {
        return string.Format(L(key), args);
    }

    private static Color WithAlpha(Color color, float alpha) {
        return new Color(color.r, color.g, color.b, alpha);
    }

    private static Sprite s_fallbackCoinSprite;
    private static Sprite s_redCrossSprite;
    private static Sprite s_backButtonSprite;
    private static bool s_backButtonSpriteResolved;

    private static Sprite BackButtonSprite() {
        if (!s_backButtonSpriteResolved) {
            s_backButtonSpriteResolved = true;
            var sprites = Resources.LoadAll<Sprite>("UI/zmlxdg/Menu/btn_exit_sheet");
            if (null != sprites) {
                foreach (var sprite in sprites) {
                    if ("btn_exit_sheet_0" == sprite.name) {
                        s_backButtonSprite = sprite;
                        break;
                    }
                }
            }
            if (null == s_backButtonSprite) s_backButtonSprite = RedCrossSprite();
        }
        return s_backButtonSprite;
    }

    /// <summary>Procedural anti-aliased red cross used for the panel's top-left cancel button.</summary>
    private static Sprite RedCrossSprite() {
        if (null != s_redCrossSprite) return s_redCrossSprite;
        const int size = 48;
        var tex = new Texture2D(size, size, TextureFormat.RGBA32, false);
        tex.hideFlags = HideFlags.HideAndDontSave;
        var px = new Color[size * size];
        var red = new Color(0.94f, 0.30f, 0.28f, 1f);
        const float halfArm = 3.1f;
        const float armStart = 11f;
        const float armEnd = 37f;
        for (int y = 0; y < size; y++) {
            for (int x = 0; x < size; x++) {
                float fx = x + 0.5f, fy = y + 0.5f;
                // Distance to the two diagonal strokes (x==y and x+y==size) restricted to the arm extent.
                float d1 = Mathf.Abs(fx - fy) * 0.70710678f;
                float d2 = Mathf.Abs(fx + fy - size) * 0.70710678f;
                float t1 = Mathf.Clamp01(Mathf.Min(fx, fy) - armStart) * Mathf.Clamp01(armEnd - Mathf.Max(fx, fy));
                float t2 = Mathf.Clamp01(Mathf.Min(fx, size - fy) - armStart) * Mathf.Clamp01(armEnd - Mathf.Max(fx, size - fy));
                float a1 = Mathf.Clamp01(halfArm + 0.5f - d1) * Mathf.Clamp01(t1 * 2f);
                float a2 = Mathf.Clamp01(halfArm + 0.5f - d2) * Mathf.Clamp01(t2 * 2f);
                float alpha = Mathf.Clamp01(Mathf.Max(a1, a2));
                px[y * size + x] = new Color(red.r, red.g, red.b, alpha);
            }
        }
        tex.SetPixels(px);
        tex.Apply();
        s_redCrossSprite = Sprite.Create(tex, new Rect(0f, 0f, size, size), new Vector2(0.5f, 0.5f), 100f);
        s_redCrossSprite.hideFlags = HideFlags.HideAndDontSave;
        return s_redCrossSprite;
    }

    private static Sprite FallbackCoinSprite() {
        if (null != s_fallbackCoinSprite) return s_fallbackCoinSprite;
        const int size = 32;
        var tex = new Texture2D(size, size, TextureFormat.RGBA32, false);
        tex.hideFlags = HideFlags.HideAndDontSave;
        var px = new Color[size * size];
        float cx = (size - 1) * 0.5f, cy = (size - 1) * 0.5f;
        for (int y = 0; y < size; y++) {
            for (int x = 0; x < size; x++) {
                float d = Mathf.Sqrt((x - cx) * (x - cx) + (y - cy) * (y - cy));
                float alpha = Mathf.Clamp01((15.5f - d) * 1.3f);
                float rim = Mathf.Clamp01((d - 9.5f) * 0.35f);
                px[y * size + x] = new Color(Mathf.Lerp(1f, 0.86f, rim), Mathf.Lerp(0.9f, 0.65f, rim), Mathf.Lerp(0.48f, 0.22f, rim), alpha);
            }
        }
        tex.SetPixels(px);
        tex.Apply();
        s_fallbackCoinSprite = Sprite.Create(tex, new Rect(0f, 0f, size, size), new Vector2(0.5f, 0.5f), 100f);
        s_fallbackCoinSprite.hideFlags = HideFlags.HideAndDontSave;
        return s_fallbackCoinSprite;
    }
}
