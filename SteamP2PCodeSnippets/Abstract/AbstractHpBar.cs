using UnityEngine;

public class AbstractHpBar : MonoBehaviour {
    protected Vector3 newScaleHolder = new Vector3();
    protected Vector2 newSizeHolder = new Vector2();

    protected const int HP_PER_SECTION = 100;
    protected float HP_PER_SECTION_F = (float)HP_PER_SECTION;

    protected float DEFAULT_HP100_WIDTH = 32.0f;
    protected float DEFAULT_HP100_HEIGHT = 5.0f;
    protected float DEFAULT_HOLDER_PADDING = 5.0f;

    // Holder (frame/backplate) geometry. The defaults reproduce the historical behaviour where the holder is
    // flushed with the fill on the left and only "DEFAULT_HOLDER_PADDING" wider. A decorated holder (the boss
    // banner) overrides these to add margin and centre itself behind the fill so its 9-slice caps stay visible.
    protected virtual float HP_HOLDER_WIDTH_EXTRA => DEFAULT_HOLDER_PADDING; // holder width = fill width + this
    protected virtual float HP_HOLDER_HEIGHT_EXTRA => 0f;                    // holder height = fill height + this
    protected virtual bool HP_HOLDER_CENTERED => false;                      // centre holder on fill, else left-align

    protected static Color[] hpColors = new Color[] {
        new Color(0x77 / 255f, 0xE9 / 255f, 0x35 / 255f),
        new Color(0x25 / 255f, 0x56 / 255f, 0x26 / 255f),
        new Color(0x4f / 255f, 0x57 / 255f, 0x18 / 255f),
        new Color(0x93 / 255f, 0x90 / 255f, 0x25 / 255f),
        new Color(0x8f / 255f, 0xC4 / 255f, 0x62 / 255f),
        new Color(0xf0 / 255f, 0xA6 / 255f, 0x08 / 255f),
        new Color(0x6E / 255f, 0xC2 / 255f, 0xBD / 255f),
    };
}
