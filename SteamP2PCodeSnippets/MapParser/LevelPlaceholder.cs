using UnityEngine;
using UnityEngine.Rendering.Universal;

namespace Assets.Scripts.MapParser {
    public class LevelPlaceholder : MonoBehaviour {
        public Light2D runtimeGlobalLight;

        public string levelIntroStoryPointId;
        public OptionalInt durationSeconds;

        // [NOTE] Per-map ambient BGM override (an Addressables id under "BGM/..."). Empty means "use the scene's
        // defaultBgmId".
        public string defaultBgmId = "";

        // [NOTE] Gameplay camera zoom for this map; 0 keeps the zoom authored on the scene's gameplay camera. Set it to
        // the scene's "cutsceneCamera.orthographicSize" where the level-intro cutscene hands over to gameplay, so the
        // two cameras agree at the cut-over. See "OfflineMapController.calcCameraCaps".
        public OptionalFloat gameplayCamOrthosize;

        // Use this for initialization
        void Start() {

        }

        // Update is called once per frame
        void Update() {

        }
    }
}