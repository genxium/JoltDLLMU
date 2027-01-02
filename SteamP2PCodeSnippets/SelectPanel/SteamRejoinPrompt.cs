using jtshared;
using TMPro;

public class SteamRejoinPrompt : AbstractSingleSelectGroup.AbstractSingleSelectPanel {
    public SysBtnsHintController sysBtnsHint;
    public ConfirmOrCancelSelectGroup yesOrNoSelectGroup;
    public TMP_Text hint;

    public void SetCallbacks(in SteamOnlineMapController theMap, in UISoundSource theUiSoundSource, in PostCancelledCallbackT thePostScopeCancelledCb) {
        base.setUiSoundSource(theUiSoundSource);
        base.setPanelScopeCallbacks(thePostScopeCancelledCb);
        map = theMap;
        yesOrNoSelectGroup.SetCallbacks(thePostConfirmedCb: () => {
            var selectedCell = yesOrNoSelectGroup.GetActiveCell();
            if (null == selectedCell) {
                return;
            }
            var selectedIdx = selectedCell.GetSelectedIdx();
            switch (selectedIdx) {
                case 0:
                    if (map.AttemptToRejoinBattle() == SteamOnlineMapController.AttemptToRejoinBattleResult.JoinRequested) {
                        ToggleUIInteractability(false);
                        TogglePlayerInput(false);
                    }
                    break;
                case 1:
                    map.OnBattleStopped("Exit from rejoinPrompt");
                    OnCancel(null);
                    break;
                default:
                    break;
            }
        }, thePostCursorMovedCb: () => {

        });
    }

    public override void ToggleUIInteractability(bool val) {
        base.ToggleUIInteractability(val);
        RefreshLocalizedText();
        if (null != yesOrNoSelectGroup) {
            yesOrNoSelectGroup.gameObject.SetActive(val);
        }
    }

    public void RefreshLocalizedText() {
        if (null == hint) {
            return;
        }
        hint.text = UiText.Get(currentSelectPanelEnabled
            ? "UI.PROMPT.DISCONNECTED_CHOOSE_ACTION"
            : "UI.PROMPT.REJOINING");
    }

    /////////////////////////////////////////////////////////////////////////////////////////
    protected SteamOnlineMapController map;


    protected override void Start() {
        base.Start();
        if (null != sysBtnsHint) {
            sysBtnsHint.setForConfirmOrCancelSelect();
        }
    }

    protected override void OnEnable() {
        base.OnEnable();
        RefreshLocalizedText();
        PlayerSettingsManager.Instance.LanguageChanged += handleLanguageChanged;
        if (null != sysBtnsHint) {
            sysBtnsHint.setForConfirmOrCancelSelect();
        }
    }

    protected override void OnDisable() {
        PlayerSettingsManager.Instance.LanguageChanged -= handleLanguageChanged;
        base.OnDisable();
        map.DisposeRejoinTimer("SteamRejoinPrompt.OnDisable");
    }

    private void handleLanguageChanged(Language language) {
        RefreshLocalizedText();
    }
}
