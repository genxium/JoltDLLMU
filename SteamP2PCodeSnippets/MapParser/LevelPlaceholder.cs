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

        // Use this for initialization
        void Start() {

        }

        // Update is called once per frame
        void Update() {

        }
    }
}