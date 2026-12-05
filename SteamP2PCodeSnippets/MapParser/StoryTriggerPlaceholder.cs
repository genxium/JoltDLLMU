using UnityEngine;

namespace Assets.Scripts.MapParser {

    public class StoryTriggerPlaceholder : MonoBehaviour {
        public OptionalInt forceCtrlRdfCount;
        public OptionalUlong forceCtrlCmd;
        public uint activatesCameraBoundId;

        // [NOTE] Foreground fade feature, scoped to ONE trigger and ONE tile layer: when this trigger fires, the
        // referenced tilemap fades out while the player stands inside camera bound "labCameraBoundId", and fades
        // back in once the player leaves that bound. 0 == feature disabled for this trigger.
        public UnityEngine.Tilemaps.Tilemap fadesTilemap;
        public float fadeSeconds = 0.35f;
        public uint labCameraBoundId;

        public int levelScore;

        public string bgmId;

        public bool isBossSavepoint;
        public uint[] bossSpeciesSet;

        // [NOTE] Level-exit gate. A "by movement" trigger carrying this flag ends the run with the normal
        // victory/settlement flow when the player reaches it (see "OfflineMapController.doUpdate").
        public bool completesLevel;

        public string storyPointId;
    }

}
