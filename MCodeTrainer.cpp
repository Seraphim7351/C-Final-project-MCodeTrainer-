// CET 2411 | Final Project: MCodeTrainer
// Two-Button Morse Code Trainer & Translator with PWM Audio & USB Serial

#include <iostream>
#include <string>
#include <vector>
#include <cmath>
#include "pico/stdlib.h"
#include "hardware/pwm.h"

#include "LED.h"
#include "button.h"
#include "potentiometer.h"
#include "timer.h"

using namespace std;

enum TrainerState
{
    IDLE,
    RECEIVING_SYMBOLS
};

// Passive speaker driver using hardware PWM (e.g., GP18 -> 330 ohm -> Speaker -> GND)
class SPEAKER
{
private:
    unsigned int pin;
    unsigned int slice;
    unsigned int channel;

public:
    SPEAKER(unsigned int p) : pin(p)
    {
        gpio_set_function(pin, GPIO_FUNC_PWM);
        slice = pwm_gpio_to_slice_num(pin);
        channel = pwm_gpio_to_channel(pin);
        // Run PWM clock at 1 MHz (150 MHz Pico 2 clock / 150 = 1 MHz)
        pwm_set_clkdiv(slice, 150.0f);
        pwm_set_enabled(slice, false);
    }

    void playTone(unsigned int freqHz)
    {
        if (freqHz == 0)
        {
            stop();
            return;
        }
        unsigned int wrap = (1000000 / freqHz) - 1;
        pwm_set_wrap(slice, wrap);
        pwm_set_chan_level(slice, channel, wrap / 2); // 50% duty cycle square wave
        pwm_set_enabled(slice, true);
    }

    void stop()
    {
        pwm_set_enabled(slice, false);
        pwm_set_chan_level(slice, channel, 0);
    }
};

class MorseTranslator
{
private:
    string currentSymbols;
    string decodedMessage;

    struct MorseEntry
    {
        const char* code;
        char letter;
    };

    const vector<MorseEntry> table = {
        {".-", 'A'},   {"-...", 'B'}, {"-.-.", 'C'}, {"-..", 'D'},  {".", 'E'},
        {"..-.", 'F'}, {"--.", 'G'},  {"....", 'H'}, {"..", 'I'},   {".---", 'J'},
        {"-.-", 'K'},  {".-..", 'L'}, {"--", 'M'},   {"-.", 'N'},   {"---", 'O'},
        {".--.", 'P'}, {"--.-", 'Q'}, {".-.", 'R'},  {"...", 'S'},  {"-", 'T'},
        {"..-", 'U'},  {"...-", 'V'}, {".--", 'W'},  {"-..-", 'X'}, {"-.--", 'Y'},
        {"--..", 'Z'}, {"-----", '0'}, {".----", '1'}, {"..---", '2'}, {"...--", '3'},
        {"....-", '4'}, {".....", '5'}, {"-....", '6'}, {"--...", '7'}, {"---..", '8'},
        {"----.", '9'}
    };

public:
    void addDot() { currentSymbols += '.'; }
    void addDash() { currentSymbols += '-'; }
    bool hasSymbols() const { return !currentSymbols.empty(); }
    string getCurrentSymbols() const { return currentSymbols; }
    string getMessage() const { return decodedMessage; }
    void clearSymbols() { currentSymbols.clear(); }

    // Returns true if currentSymbols is a complete valid code OR a valid prefix
    bool isValidPrefix() const
    {
        if (currentSymbols.empty())
            return true;
        for (const auto& entry : table)
        {
            string codeStr(entry.code);
            if (codeStr.rfind(currentSymbols, 0) == 0)
                return true;
        }
        return false;
    }

    // Decodes currentSymbols; returns '\0' if invalid sequence
    char decodeAndCommit()
    {
        char result = '\0';
        for (const auto& entry : table)
        {
            if (currentSymbols == entry.code)
            {
                result = entry.letter;
                decodedMessage += result;
                break;
            }
        }
        currentSymbols.clear();
        return result;
    }

    // Adds a single space if message is non-empty and doesn't already end with space
    bool addWordSpace()
    {
        if (!decodedMessage.empty() && decodedMessage.back() != ' ')
        {
            decodedMessage += ' ';
            return true;
        }
        return false;
    }

    // Smart backspace: clears active symbol buffer first, else deletes last character
    string backspace()
    {
        if (!currentSymbols.empty())
        {
            currentSymbols.clear();
            return "Cleared current symbols";
        }
        if (!decodedMessage.empty())
        {
            char removed = decodedMessage.back();
            decodedMessage.pop_back();
            if (removed == ' ')
                return "Deleted space";
            return string("Deleted '") + removed + "'";
        }
        return "Message already empty";
    }
};

// Helper to flash Red LED + play two low buzzes immediately on an invalid Morse sequence
void triggerInvalidFeedback(LED& redLed, SPEAKER& speaker, const string& badSeq, const string& currentMsg)
{
    cout << "Invalid sequence [" << badSeq << "] -> Cleared | Message: \""
         << currentMsg << "\"" << endl;
    for (int i = 0; i < 2; ++i)
    {
        redLed.setState(true);
        speaker.playTone(280);
        sleep_ms(80);
        redLed.setState(false);
        speaker.stop();
        sleep_ms(80);
    }
}
int main()
{
    stdio_init_all();

    LED redLed(5);              // Dot indicator & error flash
    LED yellowLed(10);          // Dash indicator
    LED greenLed(15);           // Valid decode / space indicator

    BUTTON dotBtn(16);          // Button 1: Dot (.)
    BUTTON dashBtn(17);         // Button 2: Dash (-)
    SPEAKER buzzer(18);         // Passive speaker via 330 ohm resistor
    POTENTIOMETER speedPot(ADC0); // GP26: Adjusts letter-gap timeout (max 1500ms)

    MorseTranslator trainer;
    TrainerState state = IDLE;

    TIMER gapTimer;
    TIMER chordTimer;
    TIMER chordHoldTimer;
    TIMER ledPulseTimer;
    TIMER toneTimer;
    unsigned int activeToneDurationMs = 0;

    // Single-press vs. dual-button chord states
    bool pendingDot = false;
    bool pendingDash = false;
    bool chordActive = false;
    bool chordDeleteTriggered = false;

    const unsigned int CHORD_WINDOW_MS = 60;
    const unsigned int DELETE_HOLD_MS = 250;

    // Potentiometer change tracking
    int lastReportedPercent = -10;

    sleep_ms(1500);
    cout << "=== MCodeTrainer Ready ===" << endl;
    cout << "GP16 = Dot (.) | GP17 = Dash (-) | Tap Both = Space | Hold Both (0.3s) = Delete" << endl;

    while (true)
    {
        dotBtn.update();
        dashBtn.update();

        bool dotPressed = dotBtn.justPressed();
        bool dashPressed = dashBtn.justPressed();
        bool dotDown = dotBtn.isPressed();
        bool dashDown = dashBtn.isPressed();

        // Turn off feedback LEDs after a 120ms pulse (unless holding chord)
        if (!chordActive && ledPulseTimer.expired(120))
        {
            redLed.setState(false);
            yellowLed.setState(false);
            greenLed.setState(false);
        }

        // Stop speaker tone once its duration finishes
        if (activeToneDurationMs > 0 && toneTimer.expired(activeToneDurationMs))
        {
            buzzer.stop();
            activeToneDurationMs = 0;
        }

        // Read potentiometer -> map 0..100% to 1500ms (slow) down to (fast)
        unsigned int rawPot = speedPot.read();
        int speedPercent = (rawPot * 100) / 4095;
        unsigned int letterGapMs = 1500 - ((rawPot * 1300) / 4095);

        // Print potentiometer settings whenever the dial is turned by >= 3%
        if (abs(speedPercent - lastReportedPercent) >= 3)
        {
            lastReportedPercent = speedPercent;
            cout << "[Speed Dial: " << speedPercent << "% | Letter Gap: "
                 << letterGapMs << " ms]" << endl;
        }

        // 1. Handle active dual-button chord (Tap Both = Space, Hold Both >= 250ms = Delete)
        if (chordActive)
        {
            if (!chordDeleteTriggered && dotDown && dashDown && chordHoldTimer.expired(DELETE_HOLD_MS))
            {
                chordDeleteTriggered = true;
                string action = trainer.backspace();
                redLed.setState(true);
                yellowLed.setState(true);
                ledPulseTimer.start();

                buzzer.playTone(400);
                activeToneDurationMs = 180;
                toneTimer.start();

                state = trainer.hasSymbols() ? RECEIVING_SYMBOLS : IDLE;
                gapTimer.start();
                cout << "[Hold Delete: " << action << "] Message: \""
                     << trainer.getMessage() << "\"" << endl;
            }

            if (!dotDown && !dashDown)
            {
                if (!chordDeleteTriggered)
                {
                    if (trainer.hasSymbols())
                    {
                        string rawSeq = trainer.getCurrentSymbols();
                        char decoded = trainer.decodeAndCommit();
                        if (decoded == '\0')
                        {
                            triggerInvalidFeedback(redLed, buzzer, rawSeq, trainer.getMessage());
                            chordActive = false;
                            state = IDLE;
                            sleep_ms(1);
                            continue;
                        }
                        cout << "Decoded [" << rawSeq << "] -> '" << decoded << "'" << endl;
                    }

                    if (trainer.addWordSpace())
                    {
                        greenLed.setState(true);
                        ledPulseTimer.start();
                        buzzer.playTone(950);
                        activeToneDurationMs = 90;
                        toneTimer.start();
                        cout << "[Tap Space] | Message: \"" << trainer.getMessage() << "\"" << endl;
                    }
                    else
                    {
                        cout << "[Space ignored - message empty or already ends with space]" << endl;
                    }
                }

                chordActive = false;
                chordDeleteTriggered = false;
                state = IDLE;
                gapTimer.start();
            }

            sleep_ms(1);
            continue;
        }

        // 2. Detect start of dual-button chord
        if ((dotPressed && dashDown) || (dashPressed && dotDown) ||
            (pendingDot && dashPressed) || (pendingDash && dotPressed))
        {
            pendingDot = false;
            pendingDash = false;
            chordActive = true;
            chordDeleteTriggered = false;
            chordHoldTimer.start();

            redLed.setState(true);
            yellowLed.setState(true);
            sleep_ms(1);
            continue;
        }

        // 3. Start 60ms chord window on initial single-button press
        if (dotPressed && !pendingDot)
        {
            pendingDot = true;
            chordTimer.start();
        }
        if (dashPressed && !pendingDash)
        {
            pendingDash = true;
            chordTimer.start();
        }

        // 4. Commit single Dot or Dash once 60ms chord window passes
        bool symbolAdded = false;
        if (pendingDot && chordTimer.expired(CHORD_WINDOW_MS))
        {
            pendingDot = false;
            trainer.addDot();
            redLed.setState(true);
            ledPulseTimer.start();
            buzzer.playTone(700);
            activeToneDurationMs = 90;   // Short dit beep
            toneTimer.start();
            cout << "Input: .  | Buffer: " << trainer.getCurrentSymbols() << endl;
            symbolAdded = true;
        }

        if (pendingDash && chordTimer.expired(CHORD_WINDOW_MS))
        {
            pendingDash = false;
            trainer.addDash();
            yellowLed.setState(true);
            ledPulseTimer.start();
            buzzer.playTone(700);
            activeToneDurationMs = 220;  // Longer dah beep
            toneTimer.start();
            cout << "Input: -  | Buffer: " << trainer.getCurrentSymbols() << endl;
            symbolAdded = true;
        }

        // 5. Instant bad-combo check as soon as a Dot or Dash is added
        if (symbolAdded)
        {
            if (!trainer.isValidPrefix())
            {
                string badSeq = trainer.getCurrentSymbols();
                trainer.clearSymbols();
                triggerInvalidFeedback(redLed, buzzer, badSeq, trainer.getMessage());
                state = IDLE;
            }
            else
            {
                state = RECEIVING_SYMBOLS;
                gapTimer.start();
            }
        }

        // 6. Auto-decode valid character once letterGapMs expires
        if (state == RECEIVING_SYMBOLS && gapTimer.expired(letterGapMs))
        {
            string rawSeq = trainer.getCurrentSymbols();
            char decoded = trainer.decodeAndCommit();

            if (decoded != '\0')
            {
                greenLed.setState(true);
                ledPulseTimer.start();
                buzzer.playTone(1050);
                activeToneDurationMs = 80; // Crisp confirmation chirp
                toneTimer.start();
                cout << "Decoded [" << rawSeq << "] -> '" << decoded
                     << "' | Message: \"" << trainer.getMessage() << "\"" << endl;
            }
            else
            {
                triggerInvalidFeedback(redLed, buzzer, rawSeq, trainer.getMessage());
            }

            state = IDLE;
        }

        sleep_ms(1);
    }
}
