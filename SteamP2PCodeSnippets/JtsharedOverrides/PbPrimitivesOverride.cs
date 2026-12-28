

using System;

namespace JoltCSharp {
    public class PbPrimitivesOverride : PbPrimitives {

        public const uint DEFAULT_PIXELS_PER_UNIT = 32;

        // Reflecting Pool trading chest (Pattern-F interaction; matches "TRT_REFLECTING_POOL" in "PbConsts.h").
        public new const uint TRT_REFLECTING_POOL = 10;

        public new const int DEFAULT_MELEE_HIT_SELF_STUN_FRAMES = BATTLE_DYNAMICS_FPS / 3;

        /////////////////////////////////////////////////////////////////////////////////////////

        public static PbPrimitivesOverride Instance {
            get {
                if (null != _instance) {
                    return _instance;
                }
                lock (_padLock) {
                    if (null == _instance) {
                        _instance = new PbPrimitivesOverride();
                    }
                }
                return _instance;
            }
        }

        /////////////////////////////////////////////////////////////////////////////////////////
        private static PbPrimitivesOverride _instance = null;
        private static readonly object _padLock = new object();

        private bool _initialized = false;
        protected override bool lazyInit() {
            if (_initialized) {
                return true;
            }
            bool res = base.lazyInit();
            //underlying.CrouchForcingCeilingDotThreshold = MathF.Cos((float)(Math.PI/8));
            underlying.CrouchForcingCeilingDotThreshold = MathF.Cos((float)(Math.PI / 2 - Math.PI / 720));
            underlying.InputScaleFrames = 1;
            underlying.InputScale = (1 << underlying.InputScaleFrames);
            underlying.DefaultFleeingGracePeriodRdfCnt = 2 * BATTLE_DYNAMICS_FPS;

            underlying.DefaultPickableHurtboxHalfSizeX = 10f;
            underlying.DefaultPickableHurtboxHalfSizeY = 12f;
            // Drops are reachable after ~0.13 s; the old 45-rdf gate made a fresh pickup ignore the player.
            underlying.DefaultPickableStartupFrames = 8;
            // The pickable fade clips are 6 visible frames x 32 ms (~0.19 s); 12 rdf ends them at the last frame.
            underlying.DefaultPickableDisappearingAnimFrames = 12;
            underlying.DefaultPickableConsumedAnimFrames = 45;

            // [2026-12-27] Denser DestroyedAvalon roster: 25 map-placed NPCs (BlackSaber1 doubled to 12, Wolf1 to 6)
            // plus the terminator overflow the base 24-slot NPC preallocation. AbstractJoltMapController sends this
            // override's PrimitiveConsts to native via PrimitiveConsts_Init at Start, so setting it here is enough --
            // Debug builds otherwise assert in BaseBattle::reportPreallocationOverflow (CopyRdf/ResetStartRdf) and
            // Release would clamp/drop NPCs. 40 keeps headroom for the doubled packs and future density passes.
            underlying.DefaultPreallocNpcCapacity = 40;

        underlying.DefaultPickableRisingVelY = 8f * BATTLE_DYNAMICS_FPS;
        underlying.DefaultPickableLifetimeRdfCnt = 60 * BATTLE_DYNAMICS_FPS;

        underlying.DefaultPhySysSubstepCnt = 1;
            underlying.DefaultPhySysNumVelSteps = 10u;
            underlying.DefaultPhySysNumPosSteps = 2u;
            /*
             // The physics system defaults
             
             underlying.DefaultPhySysSubstepCnt = 1; 
             underlying.DefaultPhySysNumVelSteps = 10u; 
             underlying.DefaultPhySysNumPosSteps = 2u; 
             */

            underlying.DefaultChFriction = 0.05f;
            underlying.DefaultChRestitution = 0.0f;
            underlying.GroundDashingChFriction = 0.001f;
            underlying.AntiPushChFriction = 0.5f;
            underlying.WalkstoppingChFriction = 125.0f;
            underlying.FallstoppingChFriction = 90.0f;

            underlying.BaumgarteFactor = 0.5f; // Roughly the default (i.e. 0.2), set higher for faster contact non-penetration constraint restitution
            underlying.PenetrationSlop = 0.01f; // Roughly the default (i.e. 0.02), set higher for tolerating deeper penetrations of falling bricks
            underlying.MaxPenetrationDistance = 0.1f; // World units like "PenetrationSlop", deliberately NOT rectified below -- roughly the default (i.e. 0.2) scaled down for this game's smaller bodies.

            underlying.DefaultBarrierFriction = 0.2f;
            underlying.DefaultBarrierRestitution = 0f;

            underlying.DefaultBulletFriction = 0.2f;
            underlying.DefaultBulletRestitution = 0f;

            underlying.DefaultSlipJumpGracePeriodRdfCnt = 15;
            rectifyByPPU();
            _initialized = true;
            return _initialized;
        }

        private void rectifyByPPU() {
            float frictionScaleFactor = 4.0f / DEFAULT_PIXELS_PER_UNIT;
            //underlying.DefaultBarrierFriction *= frictionScaleFactor;
            underlying.DefaultChFriction *= frictionScaleFactor;
            underlying.WalkstoppingChFriction *= (8 * frictionScaleFactor);
            underlying.FallstoppingChFriction *= (8 * frictionScaleFactor);
            underlying.AntiPushChFriction *= (8 * frictionScaleFactor);
            underlying.GroundDashingChFriction *= frictionScaleFactor;
            underlying.DefaultBulletFriction *= frictionScaleFactor;
            underlying.DefaultTrapFriction *= frictionScaleFactor;

            underlying.GravityY /= DEFAULT_PIXELS_PER_UNIT;
            underlying.GravityYJumpHolding /= DEFAULT_PIXELS_PER_UNIT;
            underlying.DefaultMinSpeedForRestitution /= DEFAULT_PIXELS_PER_UNIT;

            underlying.DefaultPickableHurtboxHalfSizeX /= DEFAULT_PIXELS_PER_UNIT;
            underlying.DefaultPickableHurtboxHalfSizeY /= DEFAULT_PIXELS_PER_UNIT;
            underlying.DefaultPickableRisingVelY /= DEFAULT_PIXELS_PER_UNIT;
            underlying.StickToGroundCorrectionLength /= DEFAULT_PIXELS_PER_UNIT;
            underlying.SpeculativeContactDistance /= DEFAULT_PIXELS_PER_UNIT;

            underlying.DefaultHalfThickness /= DEFAULT_PIXELS_PER_UNIT;
            underlying.DefaultBarrierHalfThickness /= DEFAULT_PIXELS_PER_UNIT;
            underlying.DefaultBlHalfLength /= DEFAULT_PIXELS_PER_UNIT;
            underlying.DefaultTpHalfLength /= DEFAULT_PIXELS_PER_UNIT;

            underlying.DefaultAimingRayLength /= DEFAULT_PIXELS_PER_UNIT;

            /*
            [REMINDER] Intentionally NOT scaling the following parameters because they're already small enough to match the "magic const sweet spot" of Jolt Physics engine.
            
            underlying.CollisionTolerance /= DEFAULT_PIXELS_PER_UNIT;
            underlying.PenetrationSlop /= DEFAULT_PIXELS_PER_UNIT;
            underlying.MaxPenetrationDistance /= DEFAULT_PIXELS_PER_UNIT;
            underlying.LengthEps /= DEFAULT_PIXELS_PER_UNIT;
            underlying.LengthEpsSquared /= (DEFAULT_PIXELS_PER_UNIT * DEFAULT_PIXELS_PER_UNIT);
            underlying.LengthNearlySameEps /= DEFAULT_PIXELS_PER_UNIT;
            underlying.LengthNearlySameEpsSquared /= (DEFAULT_PIXELS_PER_UNIT * DEFAULT_PIXELS_PER_UNIT);
            */
        }
    }
}
