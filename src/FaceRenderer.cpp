#include "FaceRenderer.h"
#include <Grobot_Animations.h>
#include "Config.h"
#include <esp_system.h>   // for esp_random()

static uint32_t _nextIdleSwitch = 0;
// ----- Sprite + Grobot state -----
static TFT_eSPI    *_tft     = nullptr;
static TFT_eSprite *_canvas  = nullptr;
static GrobotEyes  *_eyes    = nullptr;
static int16_t _lookX = 0, _lookY = 0;
static bool _hudOn = false;
static FaceShape _customL = {0, 0, 0, 30, 45};   // default = MOOD_NEUTRAL
static FaceShape _customR = {0, 0, 0, 30, 45};
static uint32_t _splashUntil = 0;             // 0 = inactive; else millis() at which to clear
static constexpr uint32_t SPLASH_DURATION_MS = 800;
static bool _paused = false;

// The named faces, in the eye library's cycling order (Grobot_Animations v0.1.3).
const char *const FACE_MOODS[FACE_MOOD_COUNT] = {
    "NEUTRAL", "HAPPY", "ANGRY", "SAD", "EXCITED",
    "ANNOYED", "QUESTIONING", "IDLE1", "IDLE2", "IDLE3"
};
static const char *FACE_CUSTOM = "CUSTOM";

// ----- THINKING: every number to tune is here -----
// The normal eyes jump between four corners and stop at each one. Only show:
// can show this face, so it isn't in FACE_MOODS.
static const char *FACE_THINKING = "THINKING";
static constexpr FaceShape THINKING_EYES = {0, 0, 0, 30, 45};   // topH, botH, tilt, pR, radius
static constexpr uint32_t  THINKING_CORNER_MS = 1200;           // time per corner, the jump included
static constexpr int16_t   THINKING_X = 20;                     // pixels left and right of the centre
static constexpr int16_t   THINKING_Y = 14;                     // pixels above and below the centre
struct Corner { int16_t x, y; };
static constexpr Corner THINKING_CORNERS[] = {                  // clockwise from top left
    {-THINKING_X, -THINKING_Y}, {THINKING_X, -THINKING_Y},
    {THINKING_X, THINKING_Y}, {-THINKING_X, THINKING_Y},
};
static constexpr uint32_t THINKING_CORNER_COUNT = sizeof(THINKING_CORNERS) / sizeof(THINKING_CORNERS[0]);

bool isKnownMood(const char *name)
{
    for (auto m : FACE_MOODS) if (strcmp(name, m) == 0) return true;
    return false;
}

// The face on screen when no show: is on: a FACE_MOODS name or "CUSTOM".
// Separate from config.mood, the saved setting, which only mood: changes.
static char _shownMood[16] = "NEUTRAL";

// show: puts a face on top of _shownMood without changing or saving it.
static char     _tempFace[16] = "";             // "" = no show
static int16_t  _heldLookX = 0, _heldLookY = 0; // where the eyes looked when the show began
static uint32_t _thinkingMs = 0;                // how long THINKING has run, pauses not counted
static uint32_t _thinkingTick = 0;              // millis() when _thinkingMs was last updated

static bool isShowing()  { return _tempFace[0] != '\0'; }
static bool isThinking() { return strcmp(_tempFace, FACE_THINKING) == 0; }
static const char *faceOnScreen() { return isShowing() ? _tempFace : _shownMood; }

// Cycling, done here rather than in the library's moodSwitch() so each face is
// reported. Same order, timing and random look as moodSwitch() in v0.1.3.
static int      _cycleIndex     = 0;
static uint32_t _lastCycleMs    = 0;
static uint32_t _cycleInterval  = 5000;

// Points the eyes where the face on screen looks: the current THINKING corner,
// the direction held during any other show, or the look: / cycling direction.
static void aimEyes()
{
    if (!_eyes) return;
    if (isThinking()) {
        const Corner &c = THINKING_CORNERS[(_thinkingMs / THINKING_CORNER_MS) % THINKING_CORNER_COUNT];
        _eyes->lookAt(c.x, c.y);
    } else if (isShowing()) {
        _eyes->lookAt(_heldLookX, _heldLookY);
    } else {
        _eyes->lookAt(_lookX, _lookY);
    }
}

// Applies the face on screen to the eyes without reporting it.
static void applyFace()
{
    if (!_eyes) return;
    const char *face = faceOnScreen();
    if (strcmp(face, FACE_THINKING) == 0) {
        _eyes->setEmotion(MoodData{THINKING_EYES.topH, THINKING_EYES.botH, THINKING_EYES.tilt,
                                   THINKING_EYES.pR, THINKING_EYES.radius});
    } else if (strcmp(face, FACE_CUSTOM) == 0) {
        _eyes->setEmotion(MoodData{_customL.topH, _customL.botH, _customL.tilt, _customL.pR, _customL.radius},
                          MoodData{_customR.topH, _customR.botH, _customR.tilt, _customR.pR, _customR.radius});
    } else {
        _eyes->setEmotion(String(face));
    }
}

// Ends a show, if there is one, without drawing or reporting. Cycling and the
// idle animation start a fresh wait, so an overdue face can't replace the next one.
static bool clearShow()
{
    if (!isShowing()) return false;
    _tempFace[0] = '\0';
    _lastCycleMs = millis();
    _cycleInterval = random(5000, 8000);
    _nextIdleSwitch = 0;
    return true;
}

// Changes the face and reports it. Ends a show.
static void showFace(const char *name)
{
    bool ended = clearShow();
    strncpy(_shownMood, name, sizeof(_shownMood) - 1);
    _shownMood[sizeof(_shownMood) - 1] = '\0';
    applyFace();
    if (ended) aimEyes();
    reportFace();
}

void reportFace() { Serial.printf("host_face:%s\n", faceOnScreen()); }

bool showTemporary(const char *name)
{
    if (!isKnownMood(name) && strcmp(name, FACE_THINKING) != 0) return false;
    if (!isShowing()) { _heldLookX = _lookX; _heldLookY = _lookY; }
    strncpy(_tempFace, name, sizeof(_tempFace) - 1);
    _tempFace[sizeof(_tempFace) - 1] = '\0';
    _thinkingMs = 0;              // THINKING always starts at the first corner
    _thinkingTick = millis();
    applyFace();
    aimEyes();
    reportFace();
    return true;
}

void endTemporary()
{
    if (!clearShow()) return;
    applyFace();
    aimEyes();
    reportFace();
}

const char *temporaryFace() { return _tempFace; }

// Moves THINKING on. Called only while the face is drawn, so it stops when paused.
static void serviceThinking()
{
    uint32_t now = millis();
    _thinkingMs += now - _thinkingTick;
    _thinkingTick = now;
    aimEyes();
}

// Internal helper — (re)builds the eyes with current colour state, keeping the
// face and where it looks (new eyes look straight ahead).
static void rebuildEyes()
{
    if (_eyes) { delete _eyes; _eyes = nullptr; }
    _eyes = new GrobotEyes(config.eyeColour, config.bgColour);
    applyFace();
    aimEyes();
}

void initFaceRenderer(TFT_eSPI *tft)
{
    _tft = tft;

    _canvas = new TFT_eSprite(_tft);
    if (!_canvas->createSprite(320, 140)) {     // was (320, 120)
        Serial.println("FaceRenderer: sprite alloc failed (heap fragmented?)");
        delete _canvas;
        _canvas = nullptr;
        return;
    }
    _canvas->fillSprite(config.bgColour);

    if (isKnownMood(config.mood)) {
        strncpy(_shownMood, config.mood, sizeof(_shownMood) - 1);
        _shownMood[sizeof(_shownMood) - 1] = '\0';
    }
    rebuildEyes();
    _hudOn = config.hudOn;
}

void showSplash()
{
    if (!_tft) return;
    _tft->setRotation(3); // re-orientation
    _tft->fillScreen(config.bgColour);
    _tft->setTextColor(config.eyeColour);
    _tft->setTextSize(3);
    int cx = _tft->width() / 2;
    int cy = _tft->height() / 2;
    _tft->setCursor(cx - 65, cy - 12);
    _tft->print("RSC-CYD");
    _splashUntil = millis() + SPLASH_DURATION_MS;
}

void serviceFaceRenderer()
{
    if (!_tft || !_canvas || !_eyes) return;
    if (_splashUntil != 0) {
        if (millis() < _splashUntil) return;     // still showing splash, skip render
        _tft->fillScreen(config.bgColour);       // splash done, clear before face takes over
        _splashUntil = 0;
    }
    // Nothing changes the face while it is paused (menu, pause, screen:off), so
    // nothing is reported for a face nobody can see.
    if (_paused) return;
    if (isThinking()) serviceThinking();
    bool showing = isShowing();   // cycling and the idle animation wait for show:off
    if (!showing && config.idleAnim && !config.moodAutoCycle) {
    uint32_t now = millis();
    if (_nextIdleSwitch == 0) {
        _nextIdleSwitch = now + 5000 + (esp_random() % 10000);
    } else if (now >= _nextIdleSwitch) {
        static const char* idles[] = {"IDLE1", "IDLE2", "IDLE3"};
        showFace(idles[esp_random() % 3]);   // shown only; the saved mood stays
        _nextIdleSwitch = now + 5000 + (esp_random() % 10000);
    }
    } else {
        _nextIdleSwitch = 0;
    }
    if (!showing && config.moodAutoCycle && millis() - _lastCycleMs > _cycleInterval) {
        _cycleIndex = (_cycleIndex + 1) % FACE_MOOD_COUNT;
        showFace(FACE_MOODS[_cycleIndex]);
        setLookAt(random(-30, 31), random(-20, 21));
        _lastCycleMs = millis();
        _cycleInterval = random(5000, 8000);
    }
    _eyes->renderEmotions(*_canvas);
    if (_hudOn) _eyes->HUD(*_tft);
    
}

void setEyeColour(uint16_t rgb565)
{
    if (config.eyeColour == rgb565) return;
    config.eyeColour = rgb565;
    if (_eyes) rebuildEyes();
}

void setBackgroundColour(uint16_t rgb565)
{
    if (config.bgColour == rgb565) return;
    config.bgColour = rgb565;
    if (_canvas) _canvas->fillSprite(config.bgColour);
    if (_eyes) rebuildEyes();
}

void drawTouchMarker(int x, int y)
{
    if (!_tft) return;
    _tft->fillCircle(x, y, 5, TFT_GREEN);
}

void setMood(const char *moodName)
{
    strncpy(config.mood, moodName, sizeof(config.mood) - 1);
    config.mood[sizeof(config.mood) - 1] = '\0';
    showFace(config.mood);
}

// During a show the direction is only stored; the eyes take it when the show ends.
void setLookAt(int16_t x, int16_t y) { if (!_eyes) return; _lookX = x; _lookY = y; if (!isShowing()) aimEyes(); }
void getLookAt(int16_t &x, int16_t &y) { x = _lookX; y = _lookY; }
void triggerBlink() { if (_eyes) _eyes->blinkNow(); }
void setHud(bool on) { _hudOn = on; }

void setFaceCustom(const FaceShape &shape) {
    _customL = shape;
    _customR = shape;
    showFace(FACE_CUSTOM);
}
void setFaceLeft(const FaceShape &shape) {
    _customL = shape;
    showFace(FACE_CUSTOM);
}
void setFaceRight(const FaceShape &shape) {
    _customR = shape;
    showFace(FACE_CUSTOM);
}
void getFaceLeft (FaceShape &out) { out = _customL; }
void getFaceRight(FaceShape &out) { out = _customR; }
void pauseFace()    { _paused = true; }
void resumeFace()
{
    if (_paused) _thinkingTick = millis();   // the paused time doesn't count
    _paused = false;
}
bool isFacePaused() { return _paused; }
void resetFaceState() { rebuildEyes(); }