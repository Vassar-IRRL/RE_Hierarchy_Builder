/* ═════════════════════════════════════════════════════════════════════════════
   ETHOLOGY ROBOT — the whole program, in one file

   Everything this robot can do is in this file. There are no other files, no
   classes to open, and nothing hidden anywhere. If you want to know what the
   robot does when it hits a wall, scroll down to escapeFrontCollision() and
   read it. That is the whole answer.

   ── HOW TO READ IT ───────────────────────────────────────────────────────────

   Start at loop(), at the very bottom. It is a short list of questions and it
   is the entire decision the robot makes. Everything above it exists only so
   that loop() can be that short.

   The file is in the order the robot works in:

       1. PINS           which wire goes where
       2. TUNING         the numbers you will want to change
       3. SENSE          reading the world
       4. ACT            moving the wheels
       5. QUESTIONS      the yes/no checks the robot asks
       6. BEHAVIOURS     what it does about the answers
       7. setup / loop   the program itself

   ── THE IDEA ─────────────────────────────────────────────────────────────────

   The robot checks a short list of questions, in order, every tick. The FIRST
   question that answers yes decides what it does, and the rest of the list is
   ignored for that tick. That is the whole architecture: an ordered list where
   the top wins.

   So the ORDER of the rungs in loop() matters more than any single behaviour.
   Move escapeFrontCollision() to the bottom and the robot will happily grind
   against a wall while it follows a light, because something above it answered
   yes first.

   ── EVERY BEHAVIOUR IS HERE, NOT JUST THE ONES IN USE ────────────────────────

   This file contains all eight behaviours even though loop() only uses some of
   them. That is deliberate. You are allowed to read code the robot is not
   currently running, and swapping a behaviour into the hierarchy should not
   require downloading a different sketch.

   ── WHICH WAY DOES IT TURN? ──────────────────────────────────────────────────

   Every turn in this file follows one rule, and the rule was established by
   WATCHING THE ROBOT, not by reasoning about the numbers:

       drive(+, -, seconds)      rotates RIGHT, clockwise seen from above
       drive(-, +, seconds)      rotates LEFT, anticlockwise

   So drive(40, -40, 0.5) spins right for half a second.

   When both numbers have the SAME sign the robot arcs instead of spinning:

       drive( 80,  80, t)        straight forward
       drive( 50,  70, t)        forward, curving LEFT   (left wheel slower)
       drive(-40, -80, t)        reversing, front swings RIGHT

   Read any behaviour below against this rule and you can tell what it does
   without running it. That is worth more than it sounds. approachLight() had
   its two turns backwards for months, in every version of this robot, and
   nobody caught it by reading the numbers — a lamp and thirty seconds caught
   it. If you change a turn, watch it.
   ═════════════════════════════════════════════════════════════════════════════ */

#include <Servo.h>


/* ═══ 1. PINS ═════════════════════════════════════════════════════════════════
   Which physical wire is plugged into which pin on the board.             */

const int LEFT_SERVO_PIN  = 6;
const int RIGHT_SERVO_PIN = 5;

const int LEFT_LIGHT_PIN  = A2;
const int RIGHT_LIGHT_PIN = A3;

const int LEFT_PROX_PIN   = A0;
const int RIGHT_PROX_PIN  = A1;

// Bumpers are switches. INPUT_PULLUP holds the pin HIGH until the switch
// closes, so a PRESSED bumper reads 0 and an untouched one reads 1. That is
// backwards from what you would guess, and it is why the checks below compare
// against 0 rather than 1.
const int LEFT_FRONT_BUMP_PIN  = 4;
const int RIGHT_FRONT_BUMP_PIN = 2;

// The back bumpers. Wired and confirmed: back LEFT on D8, back RIGHT on D7.
//
// Worth knowing if you ever rewire them: an unconnected INPUT_PULLUP pin reads
// 1, the same as a bumper that is not pressed. So a loose wire here does not
// fail loudly — escape_back just never fires, which looks exactly like a robot
// ignoring you. Press each one and watch the Serial Monitor before assuming.
const int LEFT_BACK_BUMP_PIN  = 8;
const int RIGHT_BACK_BUMP_PIN = 7;


/* ═══ 2. TUNING ═══════════════════════════════════════════════════════════════
   The numbers worth changing. Every one of these was found by running the
   robot and watching it, not by calculation. Change them the same way.    */

// How close something has to be, in centimetres, before the robot calls it
// "near". Proximity readings only ever run from 60 down to 18, so a threshold
// above 60 means ALWAYS near and below 18 means NEVER near.
const int PROX_THRESHOLD = 35;

// How lopsided the light has to be before the robot calls it "off to one
// side". This is a DIFFERENCE between the two light sensors, not a brightness.
// Lower it and the robot chases faint differences; raise it and it ignores
// all but a strong lamp.
const int LIGHT_THRESHOLD = 25;

// Wheel speeds, as a percentage of full speed.
const int CRUISE_SPEED    = 80;
const int ARC_INNER_SPEED = 50;   // the wheel on the inside of a turn
const int ARC_OUTER_SPEED = 70;   // the wheel on the outside

// How long each move lasts, in seconds.
const float CRUISE_SECONDS = 0.1;   // one tick of driving straight
const float TURN_SECONDS   = 0.5;   // one deliberate turn
const float ESCAPE_SECONDS = 1.2;   // backing away from a collision

// A cruise arc holds its direction for a random stretch inside this range, in
// milliseconds. Without this the robot re-picked a direction ten times a
// second and the turns cancelled out, which looked exactly like driving
// straight.
const unsigned long ARC_HOLD_MIN_MS = 700;
const unsigned long ARC_HOLD_MAX_MS = 1900;


/* ═══ 3. SENSE ════════════════════════════════════════════════════════════════
   Reading the world. Each tick we read every sensor once and store the answer
   in one of these variables, so that every behaviour in a single tick is
   deciding from the SAME readings.                                        */

int leftLight  = 0;    // 0 = dark, 100 = bright
int rightLight = 0;
int lightGradient = 0; // rightLight - leftLight. Positive means brighter right.

int leftProx  = 60;    // centimetres, 60 = nothing there, 18 = touching
int rightProx = 60;

int leftFrontBump  = 1;   // 1 = not pressed, 0 = pressed
int rightFrontBump = 1;
int leftBackBump   = 1;
int rightBackBump  = 1;


// Turn a light sensor's raw 0..1023 reading into 0 = dark, 100 = bright.
//
// TWO KINDS OF LIGHT SENSOR EXIST and they read opposite ways round. This
// line is written for the sensor where a HIGH raw reading means DARK. If the
// Serial Monitor shows a LOW number for the sensor you are shining a lamp on,
// you have the other kind — swap the last two numbers in the map() below.
//
// Nothing else in the file needs to change, because everything below works in
// "0 = dark, 100 = bright" and nothing below reads the raw value.
int readLight(int pin) {
    int raw = analogRead(pin);
    return map(raw, 0, 1023, 100, 0);
}


// Turn a proximity sensor's raw reading into rough centimetres.
//
// The sensor is not linear and not trustworthy at the extremes, so the raw
// value is first clamped into the band where it means anything (120..720) and
// then mapped onto 60..18 cm. Note that the output runs DOWNWARD: a big raw
// reading means something is close.
//
// It never returns 0 and never returns more than 60, so do not write a check
// waiting for either.
int readProximity(int pin) {
    int raw = analogRead(pin);
    int clamped = constrain(raw, 120, 720);
    return map(clamped, 120, 720, 60, 18);
}


// Read every sensor once and store the answers.
void readSensors() {
    // Stop the wheels first, for two reasons. A servo latches: it keeps doing
    // whatever it was last told until something tells it otherwise, so without
    // this, "no behaviour applies" would mean "carry on regardless". And a
    // running motor injects electrical noise into analogRead().
    stopWheels();

    leftLight  = readLight(LEFT_LIGHT_PIN);
    rightLight = readLight(RIGHT_LIGHT_PIN);
    lightGradient = rightLight - leftLight;

    leftProx  = readProximity(LEFT_PROX_PIN);
    rightProx = readProximity(RIGHT_PROX_PIN);

    leftFrontBump  = digitalRead(LEFT_FRONT_BUMP_PIN);
    rightFrontBump = digitalRead(RIGHT_FRONT_BUMP_PIN);
    leftBackBump   = digitalRead(LEFT_BACK_BUMP_PIN);
    rightBackBump  = digitalRead(RIGHT_BACK_BUMP_PIN);
}


/* ═══ 4. ACT ══════════════════════════════════════════════════════════════════
   Moving the wheels. Every behaviour in this file moves the robot by calling
   drive(), and drive() is the only place in the program that talks to the
   servos.                                                                 */

Servo leftWheel;
Servo rightWheel;

// The pulse width, in microseconds, at which each wheel does NOT turn.
//
// These are continuous rotation servos: they take a pulse width and spin, and
// somewhere in the middle is a width at which they sit still. 1500 is the
// nominal value and a fine starting point, but it is not a fact about your
// particular servos — a measured pair sat still anywhere from 1500 to 1600.
// If the robot creeps while stopped, measure yours and change these.
const int LEFT_NEUTRAL_US  = 1500;
const int RIGHT_NEUTRAL_US = 1500;

// How far either side of neutral a 100% command reaches.
const int SPAN_US = 600;


// Drive both wheels at a percentage of full speed, and hold for `seconds`.
//
// Range is -100 to 100. Positive is forward, negative is reverse, 0 is stopped.
//
//     drive( 80,  80, 0.1)    straight forward
//     drive( 40, -40, 0.5)    spin RIGHT (clockwise)
//     drive(-40,  40, 0.5)    spin LEFT  (anticlockwise)
//
// ── WHY THE TWO LINES BELOW LOOK DIFFERENT ──────────────────────────────────
//
// One line ADDS to neutral and the other SUBTRACTS. That is not a mistake.
//
// The two servos are mounted facing opposite directions, because they are on
// opposite sides of the robot. A pulse that spins the left wheel forward spins
// the right wheel backward, since "forward" is a different physical direction
// for each of them. Flipping the sign on one side is what makes
// drive(80, 80, t) mean "both wheels drive the robot forward" instead of
// "the robot spins on the spot".
//
// Everything above this function works in forward-is-positive and never has to
// think about it. This is the one place in the program that knows.
void drive(int leftPercent, int rightPercent, float seconds) {
    leftPercent  = constrain(leftPercent,  -100, 100);
    rightPercent = constrain(rightPercent, -100, 100);

    int leftMicros  = LEFT_NEUTRAL_US  + (leftPercent  * SPAN_US) / 100;
    int rightMicros = RIGHT_NEUTRAL_US - (rightPercent * SPAN_US) / 100;

    // Never ask a servo for a pulse outside what it can take.
    leftMicros  = constrain(leftMicros,  900, 2100);
    rightMicros = constrain(rightMicros, 900, 2100);

    leftWheel.writeMicroseconds(leftMicros);
    rightWheel.writeMicroseconds(rightMicros);

    if (seconds > 0.0) {
        delay((unsigned long)(seconds * 1000.0));
    }
}


// Hold both wheels still. This writes the neutral pulse width, which is what
// actually stops a continuous rotation servo.
void stopWheels() {
    leftWheel.writeMicroseconds(LEFT_NEUTRAL_US);
    rightWheel.writeMicroseconds(RIGHT_NEUTRAL_US);
}


/* ═══ 5. QUESTIONS ════════════════════════════════════════════════════════════
   Each of these answers one yes-or-no question about the readings taken this
   tick. They only ever LOOK at the world; none of them move the robot.

   loop() asks them in order, and the first yes wins.                       */

// Has either FRONT bumper been pressed? Remember: pressed reads 0.
bool frontBumperHit() {
    if (leftFrontBump == 0 || rightFrontBump == 0) {
        return true;
    }
    return false;
}

// Has either BACK bumper been pressed? See the warning in the pins section:
// on an unwired robot this always answers no.
bool backBumperHit() {
    if (leftBackBump == 0 || rightBackBump == 0) {
        return true;
    }
    return false;
}

// Is anything close on either side?
bool objectNear() {
    if (leftProx <= PROX_THRESHOLD || rightProx <= PROX_THRESHOLD) {
        return true;
    }
    return false;
}

// Is the light clearly stronger on one side than the other?
//
// abs() throws away WHICH side, because this question is only "is it
// lopsided at all". The behaviours that act on it look at the sign itself.
bool lightOffToOneSide() {
    if (abs(lightGradient) >= LIGHT_THRESHOLD) {
        return true;
    }
    return false;
}


/* ═══ 6. BEHAVIOURS ═══════════════════════════════════════════════════════════
   What the robot does. One function per behaviour, each short enough to read
   in a single glance.

   They come in pairs that differ only in which way they turn: avoid and
   approach, for objects and for light. Compare a pair side by side and the
   turning rule at the top of this file is doing all the work.             */


// ── COLLISION ───────────────────────────────────────────────────────────────

// Back away from whatever we just ran into.
void escapeFrontCollision() {
    bool left  = (leftFrontBump  == 0);
    bool right = (rightFrontBump == 0);

    if (left && right) {
        // Pinned head-on. Backing straight out leaves the robot still facing
        // the obstacle, so it drives into it again. Spin instead, for twice
        // as long, to be sure it is pointing somewhere else.
        drive(-100, 100, ESCAPE_SECONDS * 2);
    }
    else if (left) {
        // Hit on the LEFT, so reverse with the front swinging RIGHT, away.
        drive(-40, -80, ESCAPE_SECONDS);
    }
    else if (right) {
        drive(-80, -40, ESCAPE_SECONDS);
    }
}


// Something hit us from behind, so drive forward out of it.
void escapeBackCollision() {
    drive(100, 100, ESCAPE_SECONDS);
}


// ── OBJECTS ─────────────────────────────────────────────────────────────────

// Turn away from something close, before touching it.
void avoidObject() {
    if (rightProx <= PROX_THRESHOLD) {
        drive(-40, 40, TURN_SECONDS);      // object right -> spin LEFT, away
    }
    else if (leftProx <= PROX_THRESHOLD) {
        drive(40, -40, TURN_SECONDS);      // object left  -> spin RIGHT, away
    }
}


// Steer toward something close.
//
// Note that this one ARCS rather than spinning: it keeps driving forward while
// it turns, because stopping to rotate toward an object you are approaching
// wastes the approach. The both-sides case drives straight, because an object
// dead ahead needs no steering — without that case, an object centred in front
// of the robot falls through every branch and nothing happens.
void approachObject() {
    bool right = (rightProx <= PROX_THRESHOLD);
    bool left  = (leftProx  <= PROX_THRESHOLD);

    if (right && left) {
        drive(CRUISE_SPEED, CRUISE_SPEED, CRUISE_SECONDS);
    }
    else if (right) {
        drive(60, 40, CRUISE_SECONDS);     // object right -> curve RIGHT, toward
    }
    else if (left) {
        drive(40, 60, CRUISE_SECONDS);     // object left  -> curve LEFT, toward
    }
}


// ── LIGHT ───────────────────────────────────────────────────────────────────
//
// lightGradient is rightLight minus leftLight, so a POSITIVE gradient means
// the right side is brighter.
//
// These two functions are mirror images, and in the original firmware they
// were accidentally each other's: approachLight fled the lamp and avoidLight
// chased it, for months, in every version. The turning rule at the top of this
// file is what makes the difference readable. Use it, and still watch.

// Turn toward the brighter side.
void approachLight() {
    if (lightGradient >= LIGHT_THRESHOLD) {
        drive(40, -40, TURN_SECONDS);      // brighter right -> spin RIGHT, toward
    }
    else if (lightGradient <= -LIGHT_THRESHOLD) {
        drive(-40, 40, TURN_SECONDS);      // brighter left  -> spin LEFT,  toward
    }
}


// Turn away from the brighter side.
void avoidLight() {
    if (lightGradient >= LIGHT_THRESHOLD) {
        drive(-40, 40, TURN_SECONDS);      // brighter right -> spin LEFT,  away
    }
    else if (lightGradient <= -LIGHT_THRESHOLD) {
        drive(40, -40, TURN_SECONDS);      // brighter left  -> spin RIGHT, away
    }
}


// ── CRUISE ──────────────────────────────────────────────────────────────────
// Cruise behaviours ask nothing, so whichever one you use always applies. That
// is why a cruise belongs at the BOTTOM of a hierarchy: put it anywhere else
// and nothing below it can ever run.

// Drive straight.
void cruiseStraight() {
    drive(CRUISE_SPEED, CRUISE_SPEED, CRUISE_SECONDS);
}


// Wander in long, lazy arcs, switching direction every so often.
//
// These two variables REMEMBER something between ticks, which makes this the
// only behaviour in the file with a memory.
bool arcGoesLeft = true;
unsigned long arcUntilMs = 0;

void cruiseArc() {
    if (millis() >= arcUntilMs) {
        arcGoesLeft = (random(2) == 0);
        arcUntilMs  = millis() + random(ARC_HOLD_MIN_MS, ARC_HOLD_MAX_MS + 1);
    }

    if (arcGoesLeft) {
        drive(ARC_INNER_SPEED, ARC_OUTER_SPEED, CRUISE_SECONDS);
    }
    else {
        drive(ARC_OUTER_SPEED, ARC_INNER_SPEED, CRUISE_SECONDS);
    }
}


/* ═══ 7. THE PROGRAM ══════════════════════════════════════════════════════════ */

void setup() {
    Serial.begin(9600);

    pinMode(LEFT_FRONT_BUMP_PIN,  INPUT_PULLUP);
    pinMode(RIGHT_FRONT_BUMP_PIN, INPUT_PULLUP);
    pinMode(LEFT_BACK_BUMP_PIN,   INPUT_PULLUP);
    pinMode(RIGHT_BACK_BUMP_PIN,  INPUT_PULLUP);

    leftWheel.attach(LEFT_SERVO_PIN);
    rightWheel.attach(RIGHT_SERVO_PIN);
    stopWheels();

    // Random arc directions are only random if the generator starts somewhere
    // unpredictable. An unconnected analog pin picks up electrical noise,
    // which is good enough for this.
    randomSeed(analogRead(A5));

    Serial.println("Ethology robot ready.");
}


// Print the readings a few times a second, so you can see what the robot saw.
// Ten lines a second is unreadable, so this is deliberately slowed down.
unsigned long lastPrintMs = 0;

void reportSensors() {
    if (millis() - lastPrintMs < 250) {
        return;
    }
    lastPrintMs = millis();

    char line[96];
    snprintf(line, sizeof(line),
             "light L%d R%d (grad %d)  prox L%d R%d cm  bumpF L%d R%d  bumpB L%d R%d",
             leftLight, rightLight, lightGradient,
             leftProx, rightProx,
             leftFrontBump, rightFrontBump,
             leftBackBump, rightBackBump);
    Serial.println(line);
}


void loop() {
    readSensors();
    reportSensors();

    /* The Hierarchy Builder replaces the rungs between the two markers below,
       and changes nothing else in this whole file.

       Read them as a list of questions asked from the top down. The first one
       that answers yes runs its behaviour, and `else` stops every question
       below it from even being asked this tick.

       The last rung is a plain `else`, with no question. That is the behaviour
       that runs when nothing else applied, so there is always something to do.

       TO CHANGE THE ROBOT BY HAND: reorder these rungs, or swap in any
       behaviour from section 6. Every one of them is already in this file. */

    // ===== BEGIN HIERARCHY =====
    if (frontBumperHit()) {
        escapeFrontCollision();
    }
    else if (objectNear()) {
        avoidObject();
    }
    else if (lightOffToOneSide()) {
        approachLight();
    }
    else {
        cruiseStraight();
    }
    // ===== END HIERARCHY =====
}
