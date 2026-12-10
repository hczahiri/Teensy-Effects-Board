
#include <Audio.h>
#include <Wire.h>
#include <Bounce.h>

// Pin settings
const uint8_t POT_DELAY  = 21;
const uint8_t POT_REVERB = 20; 
const uint8_t POT_LPF    = 23;
const uint8_t POT_CRUSH  = 22; 

const uint8_t BTN_LPF    = 14;
const uint8_t BTN_CRUSH  = 13;
const uint8_t BTN_DELAY  = 41;
const uint8_t BTN_REVERB = 40;
const uint8_t BTN_NOTE   = 39;

const uint8_t LED_LPF    = 18;
const uint8_t LED_CRUSH  = 17;
const uint8_t LED_DELAY  = 16;
const uint8_t LED_REVERB = 15;

// Pitch change button frequencies
const float notes[] = { 220.0f, 261.63f, 329.63f, 440.0f, 523.25f }; // A3 C4 E4 A4 C5
const uint8_t NUM_NOTES = sizeof(notes) / sizeof(notes[0]);
uint8_t currentNote = 1;

// Audio objects
AudioSynthWaveform     wave;
AudioEffectEnvelope    env;

AudioFilterStateVariable lpf; // output 0 = low-pass
AudioMixer4            mixLpf; // ch0 = dry, ch1 = filtered

AudioEffectBitcrusher  crusher;
AudioMixer4            mixCrush; // ch0 = dry, ch1 = crushed

AudioMixer4            mixDelayIn; // ch0 = input, ch1 = feedback
AudioEffectDelay       delayFx;
AudioMixer4            mixDelay; // ch0 = dry, ch1 = delayed

AudioEffectFreeverb    reverb;
AudioMixer4            mixReverb; // ch0 = dry, ch1 = reverb

AudioAmplifier         master;
AudioOutputUSB         usb1;

// Audio connections
AudioConnection c0 (wave, 0, env, 0);
AudioConnection c1 (env, 0, lpf, 0);
AudioConnection c2 (env, 0, mixLpf, 0);
AudioConnection c3 (lpf, 0, mixLpf, 1);
AudioConnection c4 (mixLpf, 0, crusher, 0);
AudioConnection c5 (mixLpf, 0, mixCrush, 0);
AudioConnection c6 (crusher, 0, mixCrush, 1);
AudioConnection c7 (mixCrush, 0, mixDelayIn, 0);
AudioConnection c8 (mixDelayIn, 0, delayFx, 0);
AudioConnection c9 (delayFx, 0, mixDelayIn, 1);   // feedback
AudioConnection c10(mixCrush, 0, mixDelay, 0);
AudioConnection c11(delayFx, 0, mixDelay, 1);
AudioConnection c12(mixDelay, 0, reverb, 0);
AudioConnection c13(mixDelay, 0, mixReverb, 0);
AudioConnection c14(reverb, 0, mixReverb, 1);
AudioConnection c15(mixReverb, 0, master, 0);
AudioConnection c16(master, 0, usb1, 0);
AudioConnection c17(master, 0, usb1, 1);

// Button bounce (disregard changes less than 10 ms)
Bounce bLpf    = Bounce(BTN_LPF, 10);
Bounce bCrush  = Bounce(BTN_CRUSH, 10);
Bounce bDelay  = Bounce(BTN_DELAY, 10);
Bounce bReverb = Bounce(BTN_REVERB, 10);
Bounce bNote   = Bounce(BTN_NOTE, 10);

// Effect states
bool lpfOn = false, crushOn = false, delayOn = false, reverbOn = false; // all effects off

enum { P_DELAY = 0, P_REVERB, P_LPF, P_CRUSH, NUM_POTS };
const uint8_t potPins[NUM_POTS] = { POT_DELAY, POT_REVERB, POT_LPF, POT_CRUSH };
float potVal[NUM_POTS] = {0, 0, 0, 0}; 

float delayMs = 250.0f; // delay time for pot change

elapsedMillis controlTimer; // pot timer
elapsedMillis beepTimer; // beep timer
bool beepOn = false; // beep on or no

// --------------
void readPots() {
  for (uint8_t i = 0; i < NUM_POTS; i++) {
    float raw = analogRead(potPins[i]) / 1023.0f; // 0 to 1023 divided by 1023 -- 0 to 1
    potVal[i] += 0.2f * (raw - potVal[i]); // smoothes
    potVal[i] = constrain(potVal[i], 0.0f, 1.0f); // value between 0 and 1
  }
}

void updateEffects() {

  // Lowpass filter
  float cutoff = 100.0f * powf(100.0f, potVal[P_LPF]); // 100 Hz to 10 kHz
  lpf.frequency(cutoff);
  lpf.resonance(1.2); // resonance bump 
  mixLpf.gain(0, lpfOn ? 0.0f : 1.0f); // filter on/off control, lets through if off
  mixLpf.gain(1, lpfOn ? 1.0f : 0.0f);

  // Bitcrusher filter
  int   bits = 8 - (int)(potVal[P_CRUSH] * 7.0f);         // 8 to 1 bits
  float rate = 12000.0f * powf(0.15f, potVal[P_CRUSH]);   // 12 kHz to 1.8 kHz sample rate
  crusher.bits(bits);
  crusher.sampleRate(rate);
  mixCrush.gain(0, crushOn ? 0.0f : 1.0f); // filter on/off control, lets through if off
  mixCrush.gain(1, crushOn ? 1.0f : 0.0f);

  // Delay filter
  float targetMs = 100.0f + potVal[P_DELAY] * 300.0f; // 100 to 400 ms delay
  if (fabsf(targetMs - delayMs) > 3.0f) { // smoothes
    delayMs += constrain(targetMs - delayMs, -2.0f, 2.0f); // delay time move = 2 ms
    delayFx.delay(0, delayMs);
  }
  mixDelayIn.gain(0, 1.0f);
  mixDelayIn.gain(1, delayOn ? 0.4f : 0.0f); // feedback 40%
  mixDelay.gain(0, 1.0f);
  mixDelay.gain(1, delayOn ? 0.6f : 0.0f); // feedback feedback 60%

  // Reverb filter
  reverb.roomsize(potVal[P_REVERB]);
  reverb.damping(0.5f); 
  mixReverb.gain(0, 1.0f);
  mixReverb.gain(1, reverbOn ? 0.5f : 0.0f); // reverb added at 0.5

 // Computer Volume
  master.gain(1.0f);

  // LED status
  digitalWrite(LED_LPF,    lpfOn);
  digitalWrite(LED_CRUSH,  crushOn);
  digitalWrite(LED_DELAY,  delayOn);
  digitalWrite(LED_REVERB, reverbOn);
}

// -----------------
void setup() {
  AudioMemory(300); // 300 blocks of memory

  analogReadResolution(10); // 10 bit pot reading
  analogReadAveraging(8); // 8 measurements/reading

  pinMode(BTN_LPF, INPUT_PULLUP);
  pinMode(BTN_CRUSH, INPUT_PULLUP);
  pinMode(BTN_DELAY, INPUT_PULLUP);
  pinMode(BTN_REVERB, INPUT_PULLUP);
  pinMode(BTN_NOTE, INPUT_PULLUP);

  pinMode(LED_LPF, OUTPUT);
  pinMode(LED_CRUSH, OUTPUT);
  pinMode(LED_DELAY, OUTPUT);
  pinMode(LED_REVERB, OUTPUT);

  delayFx.delay(0, delayMs);
  for (int i = 1; i < 8; i++) delayFx.disable(i); // delay taps 1-7 disabled to save memory

  // Sine wave + beep envelope
  wave.begin(0.8f, notes[currentNote], WAVEFORM_SINE);
  env.attack(10);
  env.hold(0);
  env.decay(0);
  env.sustain(1.0f);
  env.release(150);

  for (uint8_t i = 0; i < NUM_POTS; i++) potVal[i] = analogRead(potPins[i]) / 1023.0f; // each pot read
  updateEffects();
}

void loop() {
  bLpf.update(); bCrush.update(); bDelay.update(); bReverb.update(); bNote.update();

  if (bLpf.fallingEdge())    lpfOn    = !lpfOn;
  if (bCrush.fallingEdge())  crushOn  = !crushOn;
  if (bDelay.fallingEdge())  delayOn  = !delayOn;
  if (bReverb.fallingEdge()) reverbOn = !reverbOn;

  if (bNote.fallingEdge()) {
    currentNote = (currentNote + 1) % NUM_NOTES;
    wave.frequency(notes[currentNote]);
  }

  // Beep pattern 200 ms on, 800 ms off, repeats
  if (!beepOn && beepTimer >= 800) {
    env.noteOn();
    beepOn = true;
    beepTimer = 0;
  } else if (beepOn && beepTimer >= 200) {
    env.noteOff();
    beepOn = false;
    beepTimer = 0;
  }

  // Potentiometers + effect parameters updated every 10 ms
  if (controlTimer >= 10) {
    controlTimer = 0;
    readPots();
    updateEffects();
  }
}