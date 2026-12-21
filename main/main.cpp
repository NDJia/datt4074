#include "daisysp.h"
#include "daisy_seed.h"

using namespace daisysp;
using namespace daisy;

static DaisySeed  hw;

// Set max delay time to 0.75 of samplerate.
#define MAX_DELAY static_cast<size_t>(48000 * 0.75f)
#define PI 3.1416

// Oscillators:
//    - osc and osc2: used for additive synthesis
//    - ringmod: LFO used for ring modulation
static Oscillator osc, ringmod, osc2, oscSweep;
static Line       line;
static Adsr       fmEnv, ringmodEnv;
static AdEnv      fmTrig;
// static Biquad     flt;
// static ReverbSc   reverb;
// static Metro      tick1;
static Limiter    limit;
static DelayLine<float, MAX_DELAY> delay1, delay2;


bool fmGate = false;
bool ringmodGate = false;
// bool lineStarted = false;
// bool panEnabled = false;
float mainVolume = 1.0;
float phaseShift = 0.0;
float panLeft;
float osc1Freq = 440.0, osc2Freq = 441.0;

static void AudioCallback(AudioHandle::InterleavingInputBuffer  in,
                          AudioHandle::InterleavingOutputBuffer out,
                          size_t                                size)
{
    float osc_out, osc2_out, ringmod_out;
    float osc_sum, output_dry, output_wet;
    float del_out1, del_out2, feedback1, feedback2;
    for(size_t i = 0; i < size; i += 2)
    {
        // flt.SetRes(fmEnv.Process(fmGate)*100.0 + 15.0);
        
        osc.PhaseAdd(phaseShift);

        osc_out = osc.Process();
        osc2_out = osc2.Process();

        osc_sum = osc_out + osc2_out;

        // ringmod.SetFreq(10.0 - 9.9*fmEnv.Process(fmGate));
        ringmod_out = ringmod.Process() + 0.1;

        output_dry = osc_sum * ringmod_out;

        // reverb.Process(output_dry, NULL, &output_wet, NULL);
        del_out1 = delay1.Read();
        feedback1 = (del_out1 * 0.75f) + output_dry;
        del_out2 = delay2.Read();
        feedback2 = (del_out2 * 0.25f) + output_dry;

        output_wet = output_dry + del_out1 + del_out2;
        // output_wet = output_dry + del_out1;

        // left out
        out[i] = output_wet * panLeft * mainVolume;
        // out[i] = osc_out;

        // right out
        out[i + 1] = output_wet * (1.0 - panLeft) * mainVolume;
        // out[i + 1] = osc_out;
    }

    
    limit.ProcessBlock(out, size, 0.7);
}


int main(void)
{
    // initialize seed hardware and daisysp modules
    float sample_rate;
    hw.Configure();
    hw.Init();
    hw.SetAudioBlockSize(4);
    sample_rate = hw.AudioSampleRate();

    // initialize the sine oscillator
    osc.Init(sample_rate);
    osc.SetWaveform(Oscillator::WAVE_SIN);
    osc.SetFreq(440);
    osc.SetAmp(0.3);

    // initialize the other sine oscillator
    osc2.Init(sample_rate);
    osc2.SetWaveform(Oscillator::WAVE_SIN);
    osc2.SetFreq(440.1);
    osc2.SetAmp(0.3);

    // initialize the low frequency oscillator
    ringmod.Init(sample_rate);
    ringmod.SetWaveform(Oscillator::WAVE_SIN);
    ringmod.SetFreq(1.0);
    ringmod.SetAmp(0.4);

    // initialize biquad filter
    // flt.Init(sample_rate);
    // flt.SetCutoff(500);

    //setup metro
    // tick1.Init(2.0f, sample_rate);

    // intialize line
    line.Init(sample_rate);

    //setup reverb
    // reverb.Init(sample_rate);
    // reverb.SetFeedback(0.9f);
    // reverb.SetLpFreq(15000.0f);

    // initialize fmEnv
    fmEnv.Init(sample_rate);
    fmEnv.SetTime(ADSR_SEG_ATTACK, 0.8);
    fmEnv.SetTime(ADSR_SEG_DECAY, 1.0);
    fmEnv.SetTime(ADSR_SEG_RELEASE, 0.5);

    fmEnv.SetSustainLevel(0.5);

    // initialize fmEnv
    ringmodEnv.Init(sample_rate);
    ringmodEnv.SetTime(ADSR_SEG_ATTACK, 0.5);
    ringmodEnv.SetTime(ADSR_SEG_DECAY, 0.4);
    ringmodEnv.SetTime(ADSR_SEG_RELEASE, 0.5);

    ringmodEnv.SetSustainLevel(0.7);

    // Limiter setup
    limit.Init();

    // Multitap delay setup
    delay1.Init();
    delay2.Init();

    delay1.SetDelay(sample_rate * 0.75f);
    delay2.SetDelay(sample_rate * 0.45f);

    // == Setup for five hardware knobs
    AdcChannelConfig knobs[6];
    
    knobs[0].InitSingle(hw.GetPin(21)); // lower orange knob
    knobs[1].InitSingle(hw.GetPin(22)); // upper orange knob
    knobs[2].InitSingle(hw.GetPin(23)); // upper green knob
    knobs[3].InitSingle(hw.GetPin(24)); // white knob
    knobs[4].InitSingle(hw.GetPin(25)); // blue knob
    knobs[5].InitSingle(hw.GetPin(28)); // lower green knob


    // //Initialize the adc with the config
    hw.adc.Init(knobs, 6);

    //Start reading values
    hw.adc.Start();

    // button setup
    Switch button1, button2, button3, button4;
    button1.Init(hw.GetPin(0));
    button2.Init(hw.GetPin(1));
    button3.Init(hw.GetPin(2));
    button4.Init(hw.GetPin(3));

    // start audio callback
    hw.StartAudio(AudioCallback);


    // hardware processing should go in this loop
    while(1) {
        button1.Debounce();
        button2.Debounce();
        button3.Debounce();
        button4.Debounce();

        float lowerOrangeKnob = hw.adc.GetFloat(0);
        float upperOrangeKnob = hw.adc.GetFloat(1);
        float upperGreenKnob = hw.adc.GetFloat(2);
        float whiteKnob = hw.adc.GetFloat(3);
        float blueKnob = hw.adc.GetFloat(4);
        float lowerGreenKnob = hw.adc.GetFloat(5);
        // // test knob
        // osc.SetFreq(440.0 + hw.adc.GetFloat(2)*4400.0);
        if (upperGreenKnob > 0.0001) hw.SetLed(true);
        
        // lower-left button
        if (button1.Pressed())
        {
            ringmodGate = true;
            // hw.SetLed(true);
        }
        else
        {
            ringmodGate = false;
            // hw.SetLed(false);
        }

        // Upper-right button
        if (button2.Pressed())
        {
            fmGate = true;
        }
        else
        {
            fmGate = false;
        }

        // Upper-left button
        if (button3.Pressed())
        {
            // panEnabled = true;
            panLeft = (sin(System::GetNow()/575.0) + 1.0) / 2.0;
        }
        else
        {
            panLeft = 0.5;
            // panEnabled = false;
        }

        // Lower-right button
        if (button4.Pressed())
        {
            hw.SetLed(true);
        }
        else
        {
            hw.SetLed(false);
        }

        osc.SetFreq(440.0f + upperOrangeKnob*440.0f);
        osc2.SetFreq(220.0f + lowerOrangeKnob*661.0f);
        // ringmod.SetAmp(lowerGreenKnob*0.9f);

        mainVolume = blueKnob;
        // reverb.SetFeedback(0.1 + whiteKnob*0.88f);
        phaseShift = lowerGreenKnob / 10.0f;
        // osc.PhaseAdd(phaseShift);

        ringmod.SetFreq(10.0 + lowerGreenKnob*5.0 - 4.9*fmEnv.Process(fmGate));

        // if (panEnabled)
        //     panLeft = (sin(System::GetNow()) + 1.0) / 2.0;
        // else
        //     panLeft = 0.5;

        System::Delay(10);
    }
}
