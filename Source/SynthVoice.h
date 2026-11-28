#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>

// Per-block snapshot of all synth parameters
struct SynthParams
{
    int   wave[3] {};          // 0 sine, 1 triangle, 2 saw, 3 square, 4 noise
    float pitchSemis[3] {};    // octave*12 + semi + fine/100
    float level[3] {};
    int   filterType = 0;      // 0 LP24, 1 LP12, 2 HP12, 3 BP12
    float cutoff = 2000, reso = 0.2f, drive = 0.f, envAmt = 0.3f, keytrack = 0.5f;
    juce::ADSR::Parameters fEnv, aEnv;
    float lfoPitchCents = 0, lfoCutoffOct = 0;
};

class SynthVoice
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        ampEnv.setSampleRate (sr);
        filtEnv.setSampleRate (sr);
    }

    void start (int newKey, double freqHz, float velocity, float panPos, uint64_t stamp)
    {
        key = newKey;
        freq = freqHz;
        vel = velocity;
        pan = juce::jlimit (0.f, 1.f, panPos);
        age = stamp;
        if (! active)
        {
            for (int i = 0; i < 3; ++i) phase[i] = (double) ((seed = seed * 1664525u + 1013904223u) >> 8) / 16777216.0;
            ic1[0] = ic2[0] = ic1[1] = ic2[1] = 0.f;
            ampEnv.reset(); filtEnv.reset();
        }
        active = true;
        releasing = false;
        ampEnv.noteOn();
        filtEnv.noteOn();
        coefCounter = 0;
    }

    void release()
    {
        if (active && ! releasing)
        {
            releasing = true;
            ampEnv.noteOff();
            filtEnv.noteOff();
        }
    }

    void setSeed (uint32_t s) { seed = s * 2654435761u + 12345u; }

    void kill() { active = false; releasing = false; key = -1; ampEnv.reset(); filtEnv.reset(); }

    void render (float* outL, float* outR, int n, const SynthParams& p, const float* lfo)
    {
        if (! active) return;

        ampEnv.setParameters (p.aEnv);
        filtEnv.setParameters (p.fEnv);

        double ratio[3];
        for (int o = 0; o < 3; ++o) ratio[o] = std::pow (2.0, p.pitchSemis[o] / 12.0);

        const float gL = std::cos (pan * juce::MathConstants<float>::halfPi);
        const float gR = std::sin (pan * juce::MathConstants<float>::halfPi);
        const float velGain = 0.35f + 0.65f * vel;
        const float keyOct = (float) std::log2 (freq / 261.63);
        const float driveAmt = 1.f + p.drive * 6.f;
        const float driveNorm = 1.f / std::tanh (driveAmt * 0.5f + 0.0001f) * 0.5f;

        for (int i = 0; i < n; ++i)
        {
            const float lf = lfo[i];
            const double f = freq * std::pow (2.0, (double) (p.lfoPitchCents * lf) / 1200.0);

            float mix = 0.f;
            for (int o = 0; o < 3; ++o)
            {
                if (p.level[o] <= 0.0001f) continue;
                const double dt = juce::jmin (0.49, f * ratio[o] / sr);
                double t = phase[o];
                float s = 0.f;
                switch (p.wave[o])
                {
                    case 0: s = (float) std::sin (t * juce::MathConstants<double>::twoPi); break;
                    case 1: s = (float) (1.0 - 4.0 * std::abs (t - 0.5)); break;
                    case 2: s = (float) (2.0 * t - 1.0 - polyblep (t, dt)); break;
                    case 3:
                    {
                        double sq = t < 0.5 ? 1.0 : -1.0;
                        sq += polyblep (t, dt);
                        double t2 = t + 0.5; if (t2 >= 1.0) t2 -= 1.0;
                        sq -= polyblep (t2, dt);
                        s = (float) sq;
                        break;
                    }
                    default:
                        seed = seed * 1664525u + 1013904223u;
                        s = (float) ((int32_t) seed) / 2147483648.0f;
                        break;
                }
                mix += s * p.level[o];
                t += dt; if (t >= 1.0) t -= 1.0;
                phase[o] = t;
            }

            const float fe = filtEnv.getNextSample();
            const float ae = ampEnv.getNextSample();

            if (coefCounter-- <= 0)
            {
                coefCounter = 8;
                float oct = p.envAmt * 6.f * fe + p.lfoCutoffOct * lf + p.keytrack * keyOct;
                float fc = juce::jlimit (20.f, (float) (sr * 0.45), p.cutoff * std::exp2 (oct));
                g = (float) std::tan (juce::MathConstants<double>::pi * fc / sr);
                k = 2.f - 1.96f * p.reso;
                a1 = 1.f / (1.f + g * (g + k));
                a2 = g * a1; a3 = g * a2;
                // second stage (Butterworth-ish) for 24 dB
                k2 = 1.4142f;
                b1 = 1.f / (1.f + g * (g + k2));
                b2 = g * b1; b3 = g * b2;
            }

            float x = std::tanh (mix * 0.5f * driveAmt) * driveNorm * 2.f;

            // TPT state variable filter
            float v3 = x - ic2[0];
            float v1 = a1 * ic1[0] + a2 * v3;
            float v2 = ic2[0] + a2 * ic1[0] + a3 * v3;
            ic1[0] = 2.f * v1 - ic1[0];
            ic2[0] = 2.f * v2 - ic2[0];

            float y;
            switch (p.filterType)
            {
                case 0:
                {
                    float w3 = v2 - ic2[1];
                    float w1 = b1 * ic1[1] + b2 * w3;
                    float w2 = ic2[1] + b2 * ic1[1] + b3 * w3;
                    ic1[1] = 2.f * w1 - ic1[1];
                    ic2[1] = 2.f * w2 - ic2[1];
                    y = w2;
                    break;
                }
                case 1:  y = v2; break;
                case 2:  y = x - k * v1 - v2; break;
                default: y = v1 * k; break;
            }

            const float out = y * ae * velGain * 0.22f;
            outL[i] += out * gL;
            outR[i] += out * gR;
        }

        if (! ampEnv.isActive())
            kill();
    }

    bool active = false, releasing = false;
    int key = -1;
    uint64_t age = 0;

private:
    static inline double polyblep (double t, double dt)
    {
        if (t < dt)       { t /= dt; return t + t - t * t - 1.0; }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
        return 0.0;
    }

    double sr = 44100.0, freq = 440.0;
    double phase[3] {};
    float vel = 1.f, pan = 0.5f;
    uint32_t seed = 0x1234567u;
    juce::ADSR ampEnv, filtEnv;
    float ic1[2] {}, ic2[2] {};
    float g = 0, k = 2, a1 = 0, a2 = 0, a3 = 0, k2 = 1.414f, b1 = 0, b2 = 0, b3 = 0;
    int coefCounter = 0;
};
