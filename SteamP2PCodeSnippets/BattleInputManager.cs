using JoltCSharp;
using System;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.InputSystem;
using UnityEngine.InputSystem.OnScreen;
using UnityEngine.UI;

public class BattleInputManager : MonoBehaviour {
    private float joystickX, joystickY;

    private ulong realtimeBtnALevel = 0;
    private ulong cachedBtnALevel = 0;
    private bool btnAEdgeTriggerLock = false;

    private ulong realtimeBtnBLevel = 0;
    private ulong cachedBtnBLevel = 0;
    private bool btnBEdgeTriggerLock = false;
    // [M2-2] A press that arrives while the ground string cannot start or cancel is latched by the map into a
    // short buffer. This raw latch stays independent of the normal edge lock, which swallows such a press.
    private bool rawAttackPressLatch = false;

    private ulong realtimeBtnCLevel = 0;
    private ulong cachedBtnCLevel = 0;
    private bool btnCEdgeTriggerLock = false;

    private ulong realtimeBtnDLevel = 0;
    private ulong cachedBtnDLevel = 0;
    private bool btnDEdgeTriggerLock = false;

    private ulong realtimeBtnELevel = 0;
    private ulong cachedBtnELevel = 0;
    private bool btnEEdgeTriggerLock = false;
    // [M2-7] Raw E/dodge edge + one-step synthetic pulse for the offline dodge input buffer.
    private bool rawDodgePressLatch = false;
    private bool bufferedDodgeESynthetic = false;
    // "queueBufferedAttackPress" injects a B pulse for the attack input buffer. It must not leave B latched:
    // B is a modifier in EncodePatternForInitSkill ("PatternEHoldB"), so a stale B turns every later E press
    // into a HoldB pattern and breaks e.g. BladeGirl's ground slide.
    private bool bufferedAttackBSynthetic = false;

    private ulong realtimeBtnFLevel = 0;
    private ulong cachedBtnFLevel = 0;
    private bool btnFEdgeTriggerLock = false;

    private ulong realtimeBtnLLevel = 0;
    private ulong cachedBtnLLevel = 0;
    private bool btnLEdgeTriggerLock = false;

    private ulong realtimeBtnRLevel = 0;
    private ulong cachedBtnRLevel = 0;
    private bool btnREdgeTriggerLock = false;

    private Vector2 joystickInitPos;
    private float joystickKeyboardMoveRadius;
    private float joystickMoveEps;
    public GameObject joystick;
    public GameObject btnA;
    public GameObject btnB;
    public GameObject btnC;
    public GameObject btnD;
    public GameObject btnE;
    public GameObject btnF;
    private bool customEnabled = true;

    // Reflecting Pool choice bits: the same 64-bit command carries them above the existing direction/button bits.
    // They are sent even while gameplay input is disabled (Arena's card focus), so choosing/cancelling never needs a
    // separate RPC or an extra frame field. Consumed once per encoded input frame.
    private ulong pendingShopCommandBits = 0;
    private int pendingShopCommandTargetRdfId = -1;
    // Arena's live rehearsal card keeps gameplay input active; suppress only the generic Esc/Select "pause/settings"
    // action while that card is open so the same key/button merely cancels the wish.
    private bool suppressCancelAction = false;
    private const int SHOP_CHOICE_SHIFT = 12;
    private const ulong SHOP_CANCEL_BIT = 1UL << 15;

    public bool enablePlatformSpecificHiding = false;
    public Image joystickImg;
    public Sprite joystickIdle, joystickLeft, joystickRight, joystickUp, joystickDown, joystickDownLeft, joystickDownRight, joystickUpLeft, joystickUpRight;

    private AbstractJoltMapController map;
    public void SetMap(in AbstractJoltMapController val) {
        map = val;
    }

    private const float magicLeanLowerBound = 0.1f;
    private const float magicLeanUpperBound = 0.9f;

    public InputActionAsset inputActionAsset;
    private InputActionAsset runtimeActions;
    private bool inputSuspended;
    private bool customEnabledBeforeSuspension;
    private bool suspensionSubscriptionInstalled;

    void Start() {
        initPlayerInput();
        initCancelBtnPointerClickHandler();
        joystickInitPos = joystick.transform.position;
        joystickKeyboardMoveRadius = 0.5f * joystick.GetComponent<OnScreenStick>().movementRange;
        joystickMoveEps = 0.1f;
        ResetSelf();
    }

    void OnEnable() {
        ensureSuspensionSubscription();
    }

    void OnDestroy() {
        if (suspensionSubscriptionInstalled) {
            InputBindingService.LiveInputSuspensionChanged -= onLiveInputSuspensionChanged;
            suspensionSubscriptionInstalled = false;
        }
        if (null != playerInput && playerInput.actions == runtimeActions) {
            playerInput.actions = null;
        }
        if (null != runtimeActions) {
            InputBindingService.UnregisterLiveAsset(BattleBindingProfile.ProfileKey, runtimeActions);
            Destroy(runtimeActions);
            runtimeActions = null;
        }
    }

    public void OnBtnAInput(InputAction.CallbackContext context) {
        if (!customEnabled) return;
        bool rising = context.ReadValueAsButton();
        _triggerEdgeBtnA(rising);
    }

    public void OnBtnBInput(InputAction.CallbackContext context) {
        if (!customEnabled) return;
        bool rising = context.ReadValueAsButton();
        _triggerEdgeBtnB(rising);
    }

    public void OnBtnCInput(InputAction.CallbackContext context) {
        if (!customEnabled) return;
        bool rising = context.ReadValueAsButton();
        _triggerEdgeBtnC(rising);
    }

    public void OnBtnDInput(InputAction.CallbackContext context) {
        if (!customEnabled) return;
        bool rising = context.ReadValueAsButton();
        _triggerEdgeBtnD(rising);
    }

    public void OnBtnEInput(InputAction.CallbackContext context) {
        if (!customEnabled) return;
        bool rising = context.ReadValueAsButton();
        _triggerEdgeBtnE(rising);
        //Debug.LogFormat("btnELevel is changed to {0}", realtimeBtnELevel);
    }

    public void OnBtnFInput(InputAction.CallbackContext context) {
        if (!customEnabled) return;
        bool rising = context.ReadValueAsButton();
        _triggerEdgeBtnF(rising);
        //Debug.LogFormat("btnFLevel is changed to {0}", realtimeBtnFLevel);
    }

    public void OnBtnLInput(InputAction.CallbackContext context) {
        if (!customEnabled) return;
        bool rising = context.ReadValueAsButton();
        _triggerEdgeBtnL(rising);
        //Debug.LogFormat("btnLLevel is changed to {0}", realtimeBtnLLevel);
    }

    public void OnBtnRInput(InputAction.CallbackContext context) {
        if (!customEnabled) return;
        bool rising = context.ReadValueAsButton();
        _triggerEdgeBtnR(rising);
        //Debug.LogFormat("btnRLevel is changed to {0}", realtimeBtnRLevel);
    }

    public void onBtnCancelInput(InputAction.CallbackContext context) {
        if (!customEnabled || suppressCancelAction) return;
        if (context.performed) {
            OnCancel(null);
        }
    }

    public void SetCancelActionSuppressed(bool val) {
        suppressCancelAction = val;
    }

    protected void OnCancel(BaseEventData eventData) {
        attemptToCancelBattle();
    }

    public void attemptToCancelBattle() {
        map.OnSettingsClicked();
    }

    public void OnMove(InputAction.CallbackContext context) {
        if (!customEnabled) return;
        joystickX = context.ReadValue<Vector2>().normalized.x;
        joystickY = context.ReadValue<Vector2>().normalized.y;
        //Debug.Log(String.Format("(joystickX,joystickY) is changed to ({0},{1}) by touch", joystickX, joystickY));
    }

    public void OnMoveByKeyboard(InputAction.CallbackContext context) {
        if (!customEnabled) return;
        Vector2 origVal = context.ReadValue<Vector2>();
        joystickY = origVal.y;
        joystickX = 2 * origVal.x;

        //Debug.Log(String.Format("(joystickX,joystickY) is changed to ({0},{1}) by keyboard", joystickX, joystickY));

        joystick.transform.position = new Vector3(
            joystickInitPos.x + joystickKeyboardMoveRadius * joystickX,
            joystickInitPos.y + joystickKeyboardMoveRadius * joystickY,
            joystick.transform.position.z
        );
    }

    public ulong GetEncodedInput(int preStepTimerRdfId) {
        if (!customEnabled) return takePendingShopCommandBits(preStepTimerRdfId);

        var btnALevel = cachedBtnALevel;
        var btnBLevel = cachedBtnBLevel;
        var btnCLevel = cachedBtnCLevel;
        var btnDLevel = cachedBtnDLevel;
        var btnELevel = cachedBtnELevel;
        var btnFLevel = cachedBtnFLevel;
        var btnLLevel = cachedBtnLLevel;
        var btnRLevel = cachedBtnRLevel;
        if (bufferedAttackBSynthetic) {
            btnBLevel = 1;
            bufferedAttackBSynthetic = false;
        }
        if (bufferedDodgeESynthetic) {
            btnELevel = 1;
            bufferedDodgeESynthetic = false;
        }

        cachedBtnALevel = realtimeBtnALevel;
        cachedBtnBLevel = realtimeBtnBLevel;
        cachedBtnCLevel = realtimeBtnCLevel;
        cachedBtnDLevel = realtimeBtnDLevel;
        cachedBtnELevel = realtimeBtnELevel;
        cachedBtnFLevel = realtimeBtnFLevel;
        cachedBtnLLevel = realtimeBtnLLevel;
        cachedBtnRLevel = realtimeBtnRLevel;

        btnAEdgeTriggerLock = false;
        btnBEdgeTriggerLock = false;
        btnCEdgeTriggerLock = false;
        btnDEdgeTriggerLock = false;
        btnEEdgeTriggerLock = false;
        btnFEdgeTriggerLock = false;
        btnLEdgeTriggerLock = false;
        btnREdgeTriggerLock = false;

        float continuousDx = joystickX;
        float continuousDy = joystickY;
        var (dx, dy, discretizedDir) = DiscretizeDirection(continuousDx, continuousDy, joystickMoveEps);
        // "GetEncodedInput" gets called by "AbstractMapController.doUpdate()", thus a proper spot to update UI
        // TODO: Add sprites on skewed directions.
        switch (discretizedDir) {
            case 1:
                joystickImg.sprite = joystickUp;
                break;
            case 2:
                joystickImg.sprite = joystickDown;
                break;
            case 3:
                joystickImg.sprite = joystickRight;
                break;
            case 4:
                joystickImg.sprite = joystickLeft;
                break;
            case 5:
                joystickImg.sprite = joystickUpRight;
                break;
            case 6:
                joystickImg.sprite = joystickDownLeft;
                break;
            case 7:
                joystickImg.sprite = joystickDownRight;
                break;
            case 8:
                joystickImg.sprite = joystickUpLeft;
                break;
            default:
                joystickImg.sprite = joystickIdle;
                break;
        }
        ulong ret = Bindings.APP_EncodeInput(dx, dy, btnALevel, btnBLevel, btnCLevel, btnDLevel, btnELevel, btnFLevel, btnLLevel, btnRLevel)
                    | takePendingShopCommandBits(preStepTimerRdfId);
        return ret;
    }

    public void QueueReflectingPoolChoice(int optionIndex) {
        if (optionIndex < 0 || optionIndex > 2) return;
        pendingShopCommandBits = ((ulong)(optionIndex + 1)) << SHOP_CHOICE_SHIFT;
        pendingShopCommandTargetRdfId = -1;
    }

    public void QueueReflectingPoolCancel() {
        pendingShopCommandBits = SHOP_CANCEL_BIT;
        pendingShopCommandTargetRdfId = -1;
    }

    public void ClearReflectingPoolCommand() {
        pendingShopCommandBits = 0;
        pendingShopCommandTargetRdfId = -1;
    }

    /// <summary>True until "GetEncodedInput" consumes the queued wish choice/cancel bits.</summary>
    public bool HasPendingReflectingPoolCommand => 0 != pendingShopCommandBits;

    /// <summary>The first rendered RDF whose step consumes the last encoded wish command, or -1 before encoding.</summary>
    public int ReflectingPoolCommandTargetRdfId => pendingShopCommandTargetRdfId;

    /*
    [ROLLBACK-SAFE ONE-SHOT] The queued bits are drained once for the forward pre-step cursor and immediately written
    into the generating IFD by "FRONTEND_UpsertSelfCmd_With_Ifd_Output". A networked battle calls "GetEncodedInput"
    once per forward "timerRdfId" (the FixedUpdate of OnlineMapController/SteamOnlineMapController):
    "FrontendBattle::ChaseRolledBackRdfs" and "regulateCmdBeforeRender" replay natively from the already-encoded
    "ifdBuffer", "handleIncorrectlyRenderedPrediction" rewinds only "chaserRdfId" (not "timerRdfId"), and
    "OnDownsyncSnapshotReceived" only drags the timer forward. A replayed rdf is therefore never re-encoded here;
    a second read returning 0 cannot desync a rollback. "preStepTimerRdfId" only computes the local close-ack target
    RDF, not simulation state. If an owner snapshot already TCP-confirmed the IFD, the late one-shot command is
    intentionally dropped by "getOrPrefabInputFrameDownsync" and the close-ack policy re-queues it.
    */
    private ulong takePendingShopCommandBits(int preStepTimerRdfId) {
        ulong bits = pendingShopCommandBits;
        pendingShopCommandBits = 0;
        if (0 != bits) {
            var primitives = PbPrimitivesOverride.Instance.getUnderlying();
            pendingShopCommandTargetRdfId = ReflectingPoolInputTiming.ResolveAppliedRdfId(
                preStepTimerRdfId, primitives.InputDelayFrames, primitives.InputScaleFrames);
        }
        return bits;
    }

    public bool enable(bool yesOrNo) {
        if (inputSuspended) return false;
        if (customEnabled == yesOrNo) return false;
        customEnabled = yesOrNo;
        ResetSelf(); // reset upon any change of this field!

        return true;
    }

    public void TogglePlayerInput(bool yesOrNo) {
        if (inputSuspended) return;
        if (null != playerInput) {
            //Debug.Log($"{this.GetType().Name}.togglePlayerInput triggered with val={val}");
            if (yesOrNo) {
                playerInput.ActivateInput();
            } else {
                playerInput.DeactivateInput();
            }
        }
    }

    public void ResetSelf() {
        joystickX = 0;
        joystickY = 0;
        joystickImg.sprite = joystickIdle;

        realtimeBtnALevel = 0;
        cachedBtnALevel = 0;
        btnAEdgeTriggerLock = false;

        realtimeBtnBLevel = 0;
        cachedBtnBLevel = 0;
        rawAttackPressLatch = false;
        bufferedAttackBSynthetic = false;
        btnBEdgeTriggerLock = false;

        realtimeBtnCLevel = 0;
        cachedBtnCLevel = 0;
        btnCEdgeTriggerLock = false;

        realtimeBtnDLevel = 0;
        cachedBtnDLevel = 0;
        btnDEdgeTriggerLock = false;

        realtimeBtnELevel = 0;
        cachedBtnELevel = 0;
        rawDodgePressLatch = false;
        bufferedDodgeESynthetic = false;
        btnEEdgeTriggerLock = false;

        if (enablePlatformSpecificHiding && !Application.isMobilePlatform) {
            joystick.gameObject.SetActive(false);
            btnA.gameObject.SetActive(false); // if "chConfig.UseInventoryBtnB", it'll be later enabled in MapController
            btnB.gameObject.SetActive(false);
            btnE.gameObject.SetActive(false);
            if (null != btnF) {
                btnF.gameObject.SetActive(false);
            }
        }
        btnC.gameObject.SetActive(false);
        btnD.gameObject.SetActive(false);
    }

    private void _triggerEdgeBtnA(bool rising) {
        realtimeBtnALevel = (rising ? 1ul : 0ul);
        if (!btnAEdgeTriggerLock && (1 - realtimeBtnALevel) == cachedBtnALevel) {
            cachedBtnALevel = realtimeBtnALevel;
            btnAEdgeTriggerLock = true;
        }

        if (enablePlatformSpecificHiding && !Application.isMobilePlatform) return; // Save some resources on animating
        /*
        if (rising) {
            btnA.transform.DOScale(0.3f * Vector3.one, 0.2f);
        } else {
            btnA.transform.DOScale(1.0f * Vector3.one, 0.8f);
        }
        */
    }

    private void _triggerEdgeBtnB(bool rising) {
        if (rising && 0 == realtimeBtnBLevel) {
            rawAttackPressLatch = true;
        }
        realtimeBtnBLevel = (rising ? 1ul : 0ul);
        if (!btnBEdgeTriggerLock && (1 - realtimeBtnBLevel) == cachedBtnBLevel) {
            cachedBtnBLevel = realtimeBtnBLevel;
            btnBEdgeTriggerLock = true;
        }

        if (enablePlatformSpecificHiding && !Application.isMobilePlatform) return; // Save some resources on animating
        /*
        if (rising) {
            btnB.transform.DOScale(0.3f * Vector3.one, 0.2f);
        } else {
            btnB.transform.DOScale(1.0f * Vector3.one, 0.8f);
        }
        */
    }

    // [M2-2] The map consumes the raw press once per simulation step and decides whether the ground string can
    // accept it (idle or inside the active hit's cancel window). If it cannot, the map keeps the press in a
    // short buffer and calls "queueBufferedAttackPress" when the window opens.
    public bool ConsumeRawAttackPress() {
        bool pressed = rawAttackPressLatch;
        rawAttackPressLatch = false;
        return pressed;
    }

    // Force a fresh release-then-press edge even when the player is still holding B or the original tap was
    // swallowed by the edge lock: send 0 this step, then 1 on the next step.
    public void queueBufferedAttackPress() {
        cachedBtnBLevel = 0;
        btnBEdgeTriggerLock = true;
        bufferedAttackBSynthetic = true;
    }

    private void _triggerEdgeBtnC(bool rising) {
        realtimeBtnCLevel = (rising ? 1ul : 0ul);
        if (!btnCEdgeTriggerLock && (1 - realtimeBtnCLevel) == cachedBtnCLevel) {
            cachedBtnCLevel = realtimeBtnCLevel;
            btnCEdgeTriggerLock = true;
        }

        /*
        if (rising) {
            btnC.transform.DOScale(0.3f * Vector3.one, 0.2f);
        } else {
            btnC.transform.DOScale(1.0f * Vector3.one, 0.8f);
        }
        */
    }

    private void _triggerEdgeBtnD(bool rising) {
        realtimeBtnDLevel = (rising ? 1ul : 0ul);
        if (!btnDEdgeTriggerLock && (1 - realtimeBtnDLevel) == cachedBtnDLevel) {
            cachedBtnDLevel = realtimeBtnDLevel;
            btnDEdgeTriggerLock = true;
        }

        /*
        if (rising) {
            btnD.transform.DOScale(0.3f * Vector3.one, 0.5f);
        } else {
            btnD.transform.DOScale(1.0f * Vector3.one, 0.8f);
        }
        */
    }

    private void _triggerEdgeBtnE(bool rising) {
        if (rising && 0 == realtimeBtnELevel) {
            rawDodgePressLatch = true;
        }
        realtimeBtnELevel = (rising ? 1ul : 0ul);
        if (!btnEEdgeTriggerLock && (1 - realtimeBtnELevel) == cachedBtnELevel) {
            cachedBtnELevel = realtimeBtnELevel;
            btnEEdgeTriggerLock = true;
        }

        /*
        if (rising) {
            btnE.transform.DOScale(0.3f * Vector3.one, 0.5f);
        } else {
            btnE.transform.DOScale(1.0f * Vector3.one, 0.8f);
        }
        */
    }

    // [M2-7] The map consumes the raw E edge once per simulation step and, when it was pressed during a ground
    // attack that cannot yet cancel, replays it as a one-step synthetic edge when the slide becomes available.
    public bool ConsumeRawDodgePress() {
        bool pressed = rawDodgePressLatch;
        rawDodgePressLatch = false;
        return pressed;
    }

    public void queueBufferedDodgePress() {
        cachedBtnELevel = 0;
        btnEEdgeTriggerLock = true;
        bufferedDodgeESynthetic = true;
    }

    private void _triggerEdgeBtnF(bool rising) {
        realtimeBtnFLevel = (rising ? 1ul : 0ul);
        if (!btnFEdgeTriggerLock && (1 - realtimeBtnFLevel) == cachedBtnFLevel) {
            cachedBtnFLevel = realtimeBtnFLevel;
            btnFEdgeTriggerLock = true;
        }

        /*
        if (rising) {
            btnF.transform.DOScale(0.3f * Vector3.one, 0.5f);
        } else {
            btnF.transform.DOScale(1.0f * Vector3.one, 0.8f);
        }
        */
    }

    private void _triggerEdgeBtnL(bool rising) {
        realtimeBtnLLevel = (rising ? 1ul : 0ul);
        if (!btnLEdgeTriggerLock && (1 - realtimeBtnLLevel) == cachedBtnLLevel) {
            cachedBtnLLevel = realtimeBtnLLevel;
            btnLEdgeTriggerLock = true;
        }
    }

    private void _triggerEdgeBtnR(bool rising) {
        realtimeBtnRLevel = (rising ? 1ul : 0ul);
        if (!btnREdgeTriggerLock && (1 - realtimeBtnRLevel) == cachedBtnRLevel) {
            cachedBtnRLevel = realtimeBtnRLevel;
            btnREdgeTriggerLock = true;
        }
    }

    public void resumeScales() {
        btnA.transform.localScale = Vector3.one;
        btnB.transform.localScale = Vector3.one;
        btnC.transform.localScale = Vector3.one;
        btnD.transform.localScale = Vector3.one;
        btnE.transform.localScale = Vector3.one;
        if (null != btnF) {
            btnF.transform.localScale = Vector3.one;
        }
    }

    public static (int, int, int) DiscretizeDirection(float continuousDx, float continuousDy, float eps = 0.1f, bool mustHaveNonZeroX = false) {
        int dx = 0, dy = 0, encodedIdx = 0;
        float absContinuousDx = Math.Abs(continuousDx);
        float absContinuousDy = Math.Abs(continuousDy);

        if (absContinuousDx < eps && absContinuousDy < eps) {
            return (dx, dy, encodedIdx);
        }
        float criticalRatio = continuousDy / continuousDx;
        float absCriticalRatio = Math.Abs(criticalRatio);
        float downEps = 5 * eps; // dragging down is often more tentative for a player, thus give it a larger threshold!

        if (absCriticalRatio < magicLeanLowerBound && eps < absContinuousDx) {
            dy = 0;
            if (0 < continuousDx) {
                dx = +2; // right 
                encodedIdx = 3;
            } else {
                dx = -2; // left 
                encodedIdx = 4;
            }
        } else if (absCriticalRatio > magicLeanUpperBound && eps < absContinuousDy) {
            dx = 0;
            if (0 < continuousDy) {
                dy = +2; // up
                encodedIdx = 1;
            } else if (downEps < absContinuousDy) {
                dy = -2; // down
                encodedIdx = 2;
            } else {
                // else stays at "encodedIdx == 0" 
            }

            if (mustHaveNonZeroX) {
                if (0 == continuousDx) {
                    if (0 < dy) {
                        dx = +1;
                    } else {
                        dx = -1;
                    }
                } else if (0 < continuousDx) {
                    dx = +1;
                } else {
                    dx = -1;
                }

                if (0 < dx) {
                    if (0 < dy) {
                        dy = +1;
                        encodedIdx = 5;
                    } else {
                        dy = -1;
                        encodedIdx = 7;
                    }
                } else {
                    dx = -1;
                    if (0 < dy) {
                        dy = +1;
                        encodedIdx = 8;
                    } else {
                        dy = -1;
                        encodedIdx = 6;
                    }
                }
            }
        } else if (eps < absContinuousDx && eps < absContinuousDy) {
            if (0 < continuousDx) {
                dx = +1;
                if (0 < continuousDy) {
                    dy = +1;
                    encodedIdx = 5;
                } else {
                    if (downEps < absContinuousDy) {
                        dy = -1;
                        encodedIdx = 7;
                    } else {
                        dx = +2; // right 
                        encodedIdx = 3;
                    }
                }
            } else {
                // 0 > continuousDx
                dx = -1;
                if (0 < continuousDy) {
                    dy = +1;
                    encodedIdx = 8;
                } else {
                    if (downEps < absContinuousDy) {
                        dy = -1;
                        encodedIdx = 6;
                    } else {
                        dx = -2; // left 
                        encodedIdx = 4;
                    }
                }
            }
        } else {
            // just use encodedIdx = 0
        }

        return (dx, dy, encodedIdx);
    }

    /////////////////////////////////////////////////////////////////////////////////////////
    protected PlayerInput playerInput;
    public Image cancelBtn;

    protected virtual void initPlayerInput() {
        if (null == inputActionAsset) {
            Debug.LogError($"{GetType().Name}.initPlayerInput: inputActionAsset is not assigned.");
            return;
        }
        runtimeActions = InputBindingService.CreateRuntimeAsset(inputActionAsset, BattleBindingProfile.ProfileKey);
        playerInput = GetComponent<PlayerInput>();
        if (null == playerInput) {
            playerInput = gameObject.AddComponent<PlayerInput>();
            playerInput.notificationBehavior = PlayerNotifications.InvokeCSharpEvents;
        }

        InputActionMap targetMap = null;
        if (0 < runtimeActions.actionMaps.Count) {
            InputActionMap firstMap = runtimeActions.actionMaps[0];
            string requestedMap = playerInput.defaultActionMap;
            targetMap = string.IsNullOrEmpty(requestedMap) ? firstMap : runtimeActions.FindActionMap(requestedMap, false);
            if (null == targetMap) {
                if (!string.IsNullOrEmpty(requestedMap)) {
                    Debug.LogWarning($"{GetType().Name}.initPlayerInput: PlayerInput default map '{requestedMap}' is not in the battle actions; using '{firstMap.name}'.");
                }
                targetMap = firstMap;
            }
            playerInput.defaultActionMap = targetMap.name;
        }
        playerInput.actions = runtimeActions;
        if (PlayerNotifications.InvokeCSharpEvents == playerInput.notificationBehavior) {
            playerInput.onActionTriggered -= defaultActionDispatcher;
            playerInput.onActionTriggered += defaultActionDispatcher;
        }
        if (null == playerInput.currentActionMap && null != targetMap) {
            playerInput.currentActionMap = targetMap;
        }
    }

    private void ensureSuspensionSubscription() {
        if (suspensionSubscriptionInstalled) {
            return;
        }
        InputBindingService.LiveInputSuspensionChanged += onLiveInputSuspensionChanged;
        suspensionSubscriptionInstalled = true;
    }

    private void onLiveInputSuspensionChanged(bool suspended) {
        if (suspended) {
            if (inputSuspended) {
                return;
            }
            inputSuspended = true;
            customEnabledBeforeSuspension = customEnabled;
            customEnabled = false;
            ResetSelf();
        } else {
            if (!inputSuspended) {
                return;
            }
            inputSuspended = false;
            customEnabled = customEnabledBeforeSuspension;
            ResetSelf();
        }
    }

    protected class CancelBtnTrigger : EventTrigger {
        private BattleInputManager iptMgr;
        public void setBattleInputManager(BattleInputManager theIptMgr) {
            iptMgr = theIptMgr;
        }

        public override void OnPointerClick(PointerEventData eventData) {
            iptMgr.OnCancel(eventData);
        }
    }

    protected virtual void initCancelBtnPointerClickHandler() {
        if (null == cancelBtn) return;
        var existingEventTrigger = cancelBtn.GetComponent<CancelBtnTrigger>();
        if (null == existingEventTrigger) {
            existingEventTrigger = cancelBtn.gameObject.AddComponent<CancelBtnTrigger>();
            existingEventTrigger.setBattleInputManager(this);
        }
    }

    protected void defaultActionDispatcher(InputAction.CallbackContext context) {
        switch (context.action.name) {
            case "Move":
                OnMove(context);
                break;
            case "MoveByKeyboard":
                OnMoveByKeyboard(context);
                break;
            case "BtnA":
                OnBtnAInput(context);
                break;
            case "BtnB":
                OnBtnBInput(context);
                break;
            case "BtnC":
                OnBtnCInput(context);
                break;
            case "BtnD":
                OnBtnDInput(context);
                break;
            case "BtnE":
                OnBtnEInput(context);
                break;
            case "BtnF":
                OnBtnFInput(context);
                break;
            case "BtnL":
                OnBtnLInput(context);
                break;
            case "BtnR":
                OnBtnRInput(context);
                break;
            case "BtnCancel":
                onBtnCancelInput(context);
                break;
        }
    }
}
