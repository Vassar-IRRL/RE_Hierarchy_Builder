/* ═══ BLUETOOTH ═══════════════════════════════════════════════════════════════
   This section is added by the Hierarchy Builder when it writes a BLE receiver
   sketch. It is NOT in the sketch you download to upload by hand.

   What it changes: instead of the hierarchy being written into loop() as a
   chain of if/else rungs, the robot waits for one to arrive over Bluetooth and
   then runs whatever it was sent.

   Everything else — the sensors, drive(), and all eight behaviours — is the
   same code as the downloaded sketch, from the same file. There is no second
   copy of a behaviour anywhere.

   ── A WARNING ABOUT READING THIS ────────────────────────────────────────────

   loop() below cannot tell you what the robot does, because the robot does not
   know until it is told. That is the price of sending hierarchies over the
   air, and it is why the sketch you download does NOT work this way: a
   hierarchy you can read in loop() is worth more than one you can change
   without a cable.
   ═════════════════════════════════════════════════════════════════════════════ */

// Which robot this is. The picker in the Hierarchy Builder sets it, and the
// browser only talks to a robot advertising the name it asked for. Two robots
// with the same name in one room is the classic way to lose a lab period.
const char* ROBOT_NAME = "RobotA";

BLEService        pawService ("19b20000-e8f2-537e-4f6c-d104768a1214");
BLECharacteristic cmdChar    ("19b20001-e8f2-537e-4f6c-d104768a1214",
                              BLEWrite, 256);
BLECharacteristic dataChar   ("19b20002-e8f2-537e-4f6c-d104768a1214",
                              BLERead | BLENotify, 128);


/* ── The eight behaviours, by name ───────────────────────────────────────────
   The browser sends a list of names. These two functions are the only place
   that maps a name onto code, and the order here must match BEHAVIOUR_NAMES.  */

enum Behaviour {
    B_ESCAPE_FRONT = 0,
    B_ESCAPE_BACK,
    B_AVOID_OBJECT,
    B_APPROACH_OBJECT,
    B_APPROACH_LIGHT,
    B_AVOID_LIGHT,
    B_CRUISE_STRAIGHT,
    B_CRUISE_ARC,
    B_COUNT
};

const char* BEHAVIOUR_NAMES[B_COUNT] = {
    "escape_front",
    "escape_back",
    "avoid_object",
    "approach_object",
    "approach_light",
    "avoid_light",
    "cruise_straight",
    "cruise_arc"
};

// Does this behaviour want to run right now? Cruise behaviours ask nothing, so
// they always say yes — which is why one of them belongs last.
bool guardFor(int b) {
    switch (b) {
        case B_ESCAPE_FRONT:    return frontBumperHit();
        case B_ESCAPE_BACK:     return backBumperHit();
        case B_AVOID_OBJECT:    return objectNear();
        case B_APPROACH_OBJECT: return objectNear();
        case B_APPROACH_LIGHT:  return lightOffToOneSide();
        case B_AVOID_LIGHT:     return lightOffToOneSide();
        case B_CRUISE_STRAIGHT: return true;
        case B_CRUISE_ARC:      return true;
        default:                return false;
    }
}

void actionFor(int b) {
    switch (b) {
        case B_ESCAPE_FRONT:    escapeFrontCollision(); break;
        case B_ESCAPE_BACK:     escapeBackCollision();  break;
        case B_AVOID_OBJECT:    avoidObject();          break;
        case B_APPROACH_OBJECT: approachObject();       break;
        case B_APPROACH_LIGHT:  approachLight();        break;
        case B_AVOID_LIGHT:     avoidLight();           break;
        case B_CRUISE_STRAIGHT: cruiseStraight();       break;
        case B_CRUISE_ARC:      cruiseArc();            break;
        default:                                        break;
    }
}

int behaviourFromName(const String& name) {
    for (int i = 0; i < B_COUNT; i++) {
        if (name == BEHAVIOUR_NAMES[i]) {
            return i;
        }
    }
    return -1;
}


/* ── The hierarchy that arrived over the air ──────────────────────────────── */

const int MAX_RUNGS = 8;
int  hierarchy[MAX_RUNGS];
int  hierarchyLength = 0;
bool bleRunning      = false;
int  sessionNumber   = 0;

// Walk the rungs from the top. The first guard that passes runs its behaviour
// and nothing below it is asked. Same rule as the if/else chain in the
// downloaded sketch — this just cannot be read off the page.
// Which behaviour ran on the last tick, for the display. "-" means none did,
// which is worth seeing: it is what a hierarchy with no cruise rung looks like.
const char* firingName = "-";

void runHierarchy() {
    for (int i = 0; i < hierarchyLength; i++) {
        if (guardFor(hierarchy[i])) {
            firingName = BEHAVIOUR_NAMES[hierarchy[i]];
            actionFor(hierarchy[i]);
            return;
        }
    }
    firingName = "-";
}

void respond(const String& json) {
    dataChar.writeValue(json.c_str());
}

// Pull every quoted string out of the "hierarchy" array, in order.
//
// An unrecognised name is an ERROR, not something to skip. Dropping it quietly
// would run a hierarchy nobody asked for, and the robot would look like it was
// ignoring one of the behaviours rather than like it had refused the message.
bool parseHierarchy(const String& src, String& badName) {
    int open  = src.indexOf('[');
    int close = src.indexOf(']');
    if (open < 0 || close <= open) {
        return false;
    }

    hierarchyLength = 0;
    int i = open + 1;

    while (i < close) {
        int q1 = src.indexOf('"', i);
        if (q1 < 0 || q1 > close) {
            break;
        }
        int q2 = src.indexOf('"', q1 + 1);
        if (q2 < 0 || q2 > close) {
            break;
        }

        String name = src.substring(q1 + 1, q2);
        int b = behaviourFromName(name);
        if (b < 0) {
            badName = name;
            return false;
        }
        if (hierarchyLength >= MAX_RUNGS) {
            badName = "too many rungs";
            return false;
        }

        hierarchy[hierarchyLength] = b;
        hierarchyLength++;
        i = q2 + 1;
    }

    return hierarchyLength > 0;
}


void handleCommand(const String& raw) {
    // A run is a one-way door on purpose: once a robot is running a hierarchy,
    // a second send is refused rather than silently swapping its behaviour
    // mid-demonstration. Power-cycle to send another.
    if (bleRunning) {
        respond("{\"status\":\"busy\",\"session\":\"" + String(sessionNumber) + "\"}");
        return;
    }

    String bad = "";
    if (!parseHierarchy(raw, bad)) {
        if (bad.length() > 0) {
            respond("{\"status\":\"error\",\"error\":\"unknown behaviour: " + bad + "\"}");
        }
        else {
            respond("{\"status\":\"error\",\"error\":\"missing or invalid hierarchy\"}");
        }
        return;
    }

    sessionNumber++;
    bleRunning = true;

    Serial.print("Running hierarchy, session ");
    Serial.println(sessionNumber);

    respond("{\"status\":\"running\",\"session\":\"" + String(sessionNumber) + "\"}");
}


void bleSetup() {
    if (!BLE.begin()) {
        Serial.println("BLE failed to start.");
        return;
    }

    BLE.setLocalName(ROBOT_NAME);
    BLE.setDeviceName(ROBOT_NAME);
    BLE.setAdvertisedService(pawService);
    pawService.addCharacteristic(cmdChar);
    pawService.addCharacteristic(dataChar);
    BLE.addService(pawService);

    dataChar.writeValue("{\"status\":\"idle\"}");
    BLE.advertise();

    Serial.print(ROBOT_NAME);
    Serial.println(" advertising, waiting for a hierarchy.");
}


// Called once per loop(). Re-advertising is driven from here rather than from
// a disconnect handler, because a handler can be missed and this cannot.
void bleTick() {
    BLEDevice central = BLE.central();

    if (central && central.connected()) {
        if (cmdChar.written()) {
            int len = cmdChar.valueLength();
            String raw = "";
            const uint8_t* bytes = cmdChar.value();
            for (int i = 0; i < len; i++) {
                raw += (char)bytes[i];
            }
            handleCommand(raw);
        }
    }
}


/* ═══ THE DISPLAY ═════════════════════════════════════════════════════════════
   Deliberately small, and written with plain GFX calls rather than wrapped in
   a class, so you can read how it works and write your own.

   Three rules make display code on this shield bearable, and all three are
   visible below:

     1. DRAWING IS SLOW. The screen and drive() share one processor, so
        repainting everything each tick makes the robot stutter.
     2. So draw the labels ONCE, in setup, and afterwards repaint only the
        small rectangle each value sits in.
     3. Printing text over old text leaves the old pixels showing through.
        Always fillRect the area in the background colour first, then print.

   Colours are 16-bit RGB565, not the 24-bit hex you may be used to: five bits
   red, six green, five blue, packed into one number.
   ═════════════════════════════════════════════════════════════════════════════ */

GigaDisplay_GFX gfx;

const uint16_t C_BG    = 0x0000;   // black
const uint16_t C_LABEL = 0x4208;   // dim grey
const uint16_t C_TEXT  = 0xC618;   // light grey
const uint16_t C_LIVE  = 0x07E0;   // green
const uint16_t C_WAIT  = 0xFD20;   // amber
const uint16_t C_NAME  = 0x07FF;   // cyan

// Rotation 1 turns the 480x800 panel on its side, so 800 is across.
const int SCREEN_W = 800;
const int LABEL_X  = 20;
const int VALUE_X  = 320;
const int ROW_0_Y  = 96;
const int ROW_H    = 56;

void drawLabel(int row, const char* text) {
    gfx.setTextSize(3);
    gfx.setTextColor(C_LABEL);
    gfx.setCursor(LABEL_X, ROW_0_Y + row * ROW_H);
    gfx.print(text);
}

// Erase the old value, then print the new one. Rule 3 in one function.
void drawValue(int row, const char* text, uint16_t colour) {
    const int y = ROW_0_Y + row * ROW_H;
    gfx.fillRect(VALUE_X, y, SCREEN_W - VALUE_X - LABEL_X, 30, C_BG);
    gfx.setTextSize(3);
    gfx.setTextColor(colour);
    gfx.setCursor(VALUE_X, y);
    gfx.print(text);
}

void displaySetup() {
    gfx.begin();
    gfx.setRotation(1);
    gfx.setTextWrap(false);
    gfx.fillScreen(C_BG);

    gfx.setTextSize(4);
    gfx.setTextColor(C_NAME);
    gfx.setCursor(LABEL_X, 28);
    gfx.print(ROBOT_NAME);

    drawLabel(0, "state");
    drawLabel(1, "light  L R");
    drawLabel(2, "prox   L R");
    drawLabel(3, "bump   F  B");
    drawLabel(4, "firing");
}

// Called every tick, but only actually draws five times a second. Without
// that limit the screen is the slowest thing in loop() and the robot lurches.
unsigned long lastDrawMs = 0;

void displayUpdate() {
    if (millis() - lastDrawMs < 200) {
        return;
    }
    lastDrawMs = millis();

    char buf[32];

    if (bleRunning) {
        snprintf(buf, sizeof(buf), "running  s%d", sessionNumber);
        drawValue(0, buf, C_LIVE);
    }
    else {
        drawValue(0, "advertising", C_WAIT);
    }

    snprintf(buf, sizeof(buf), "%d  %d", leftLight, rightLight);
    drawValue(1, buf, C_TEXT);

    snprintf(buf, sizeof(buf), "%d  %d cm", leftProx, rightProx);
    drawValue(2, buf, C_TEXT);

    // 0 means pressed, so show the pressed ones as the loud value.
    snprintf(buf, sizeof(buf), "%s%s  %s%s",
             leftFrontBump  == 0 ? "L" : ".", rightFrontBump == 0 ? "R" : ".",
             leftBackBump   == 0 ? "L" : ".", rightBackBump  == 0 ? "R" : ".");
    drawValue(3, buf, C_TEXT);

    drawValue(4, firingName, firingName[0] == '-' ? C_LABEL : C_LIVE);
}
