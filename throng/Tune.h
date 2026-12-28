#pragma once
// Every number about how Throng sings that was chosen and not measured, by name, so that a test program can turn it (TgTest sing ... ). In the plugin they stay as they are here.
#include <array>
#include <cstring>

#define TG_NUMBERS(X) \
    X (pushLow, 350.f)      /* Pa in the lungs at no effort at all, */ \
    X (pushMore, 900.f)     /* and how much is added up to full effort */ \
    X (pushHer, 0.9f)       /* her lungs against his */ \
    X (muchLow, 0.65f)      /* how far the folds swing, in the same way */ \
    X (muchMore, 0.7f) \
    X (muchHigh, -0.35f)    /* and per octave above A3 */ \
    X (restLow, 0.02f)      /* mm between the folds at rest, */ \
    X (restSoft, 0.10f)     /* and how much more when they sing softly */ \
    X (behindHim, 0.06f)    /* mm at the back end, where they never quite meet */ \
    X (behindHer, 0.369f) \
    X (zipHim, 0.25f)       /* radians the back end closes later */ \
    X (zipHer, 0.714f) \
    X (skewHim, 0.45f)      /* how much faster they close than open */ \
    X (skewHer, -0.194f) \
    X (lagHim, 1.f)         /* radians between lower and upper edge */ \
    X (lagHer, 0.45f) \
    X (swingHim, 1.f)       /* mm */ \
    X (swingHer, 0.673f) \
    X (thickHim, 3.f)       /* mm */ \
    X (thickHer, 2.f) \
    X (rough, 0.7f)         /* noise of the air between them */ \
    X (jitter, 0.0022f)     /* one swing is not as long as the next, */ \
    X (shimmer, 0.f)        /* nor as wide */ \
    X (wallGive, 1.f)       /* soft walls: how easily they move, */ \
    X (wallSlow, 1.f)       /* how much they hold back, */ \
    X (rub, 1.f)            /* what the air loses along the way, */ \
    X (soak, 1.f)           /* and at the skin */ \
    X (dullAt, 4500.f)      /* above this it is softened by hand, */ \
    X (dullTo, 0.6f)        /* to this much */ \
    X (plug, 1.f)           /* how heavy the air between the lips is */ \
    X (depth, 76.f)         /* vibrato: cents at full depth, */ \
    X (comesAt, 0.05f)       /* seconds until it begins, */ \
    X (comesIn, 0.5f)       /* and until it is all there */ \
    X (vibEffort, 0.0004f)  /* how much it moves the effort, per cent of a semitone */ \
    X (carries, 1.f)        /* 1: in a line sung in one breath it goes on through the next note */ \
    X (rateDrift, 0.35f)    /* times a second it is quicker or slower */ \
    X (meets, 1.f)          /* 1: at a step in one breath the vibrato hurries or waits, so that the slide lands on a swing to its own side */ \
    X (meetsAt, 0.045f)     /* this many seconds after the slide */ \
    X (modest, 0.f)         /* the more they are, the less each one swings: share of the depth given up by a crowd without end */ \
    X (evenly, 0.f)         /* 1: those who start on a key together share out the swing between them, so that it never becomes one big one */ \
    X (paces, 0.f)          /* everybody in a choir has a vibrato of their own speed: share of the rate, at full spread */ \
    X (rateSwings, 0.f)     /* no swing of the vibrato is quite as long as the last: share of the rate, */ \
    X (depthSwings, 0.f)    /* nor as deep: share of the depth */ \
    X (past, 0.1f)           /* a slide goes past its note by this share of the way, and comes back */ \
    X (pastFor, 0.16f)      /* in this many seconds */ \
    X (drift, 14.f)          /* cents of slow wandering for one singer, */ \
    X (driftMore, 6.f)      /* and more in a choir */ \
    X (driftEffort, 0.15f) \
    X (under, 0.4f)          /* a note begins this share under its effort, */ \
    X (underIn, 0.22f)      /* and is up after so many seconds */ \
    X (swell, 0.f)          /* effort: a note grows by this much */ \
    X (swellIn, 0.5f)       /* in this many seconds */ \
    X (eases, 0.f)          /* and gives this much back, */ \
    X (easesIn, 1.5f)       /* over this many */ \
    X (higher, 0.f)         /* effort per octave above the middle of the voice */ \
    X (moves, 0.028f)       /* seconds a mouth takes to follow */ \
    X (opensAt, 420.f)      /* Hz: from here a high note opens the mouth */ \
    X (opensIn, 600.f) \
    X (opens, 0.55f) \
    X (smallHim, 0.0115f)   /* heads get smaller per semitone up: whoever sings high has a small one */ \
    X (smallHer, 0.009f) \
    X (sizeHim, 1.f) \
    X (sizeHer, 1.05f) \
    X (fallHim, 0.05f)      /* loudness taken back per semitone up (power of two) */ \
    X (fallHer, 0.03f) \
    X (moveEx, 0.f)         /* where her eh, oh and oo really are, against his: this much further back and more open on the chart */ \
    X (moveEy, 0.203f) \
    X (moveOx, 0.f) \
    X (moveOy, 0.f) \
    X (moveUx, -0.05f) \
    X (moveUy, 0.06f) \
    X (warmHim, 0.f)        /* dB more around warmAt, corrected by hand like dullTo */ \
    X (warmHer, 0.f) \
    X (warmAt, 1220.f)      /* Hz */ \
    X (warmWide, 1.6f)      /* the smaller, the wider */ \
    X (loudHiss, 1.f)       /* consonants: how loud s, sh, f and ch are */ \
    X (loudPuff, 1.2f)      /* p: noise at the lips */ \
    X (loudSigh, 1.f)       /* h, and the breath after p, t, k */ \
    X (darkSigh, 0.02f)     /* how high its noise reaches */ \
    X (port, 0.8f)          /* cm2 between mouth and nose */ \
    X (wideHim, 1.f)        /* mm between folds that stand open */ \
    X (wideHer, 0.85f) \
    /* dB on top, by where the mouth is on the chart: i y u, e oe o, eh a oh */ \
    X (himI, -1.25f) \
    X (himY, 0.08f) \
    X (himU, 1.41f) \
    X (himE, 1.17f) \
    X (himOe, 1.34f) \
    X (himO, 1.51f) \
    X (himEh, -0.83f) \
    X (himA, -2.84f) \
    X (himOh, -0.66f) \
    X (herI, 7.586f) \
    X (herY, 2.85f) \
    X (herU, -1.694f) \
    X (herE, -2.266f) \
    X (herOe, -0.16f) \
    X (herO, 0.456f) \
    X (herEh, -2.73f) \
    X (herA, -4.71f) \
    X (herOh, -2.13f)

namespace tg
{
struct Tune
{
#define TG_ONE(name, value) float name = value;
    TG_NUMBERS (TG_ONE)
#undef TG_ONE
    float* find (const char* what)
    {
#define TG_ONE(name, value) if (std::strcmp (what, #name) == 0) return &name;
        TG_NUMBERS (TG_ONE)
#undef TG_ONE
        return nullptr;
    }
};
} // namespace tg
