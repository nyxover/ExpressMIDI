#pragma once
// ExpressionEngine : génère en temps réel des gestes expressifs (bend d'approche,
// vibrato, pression / CC11, timbre CC74) autour des notes MIDI entrantes.
// Aucune dépendance à JUCE : testable seul (voir tests/engine_test.cpp).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace expr
{
struct Event
{
    int offset;       // position en échantillons dans le bloc
    uint8_t status;   // type + canal (0-15)
    uint8_t d1;
    uint8_t d2;       // inutilisé pour Channel Pressure (0xD0)
};

enum class Mode  { Standard = 0, MPE = 1 };
enum class Style { Natural = 0, Mellow, Expressive, Aggressive };

struct Params
{
    Mode mode = Mode::Standard;
    Style style = Style::Natural;
    float intensity = 1.0f;   // 0..1.5
    int bendRange = 2;        // demi-tons (doit correspondre à l'instrument cible)
    float humanize = 0.3f;    // 0..1
};

class Engine
{
public:
    Engine() { invalidateAll(); }

    void prepare (double sr)
    {
        sampleRate = sr;
        reset();
    }

    void reset()
    {
        voices.clear();
        counter = 0;
        invalidateAll();
        configDirty = true;
    }

    void setParams (const Params& p)
    {
        if (p.mode != params.mode || p.bendRange != params.bendRange)
            configDirty = true;
        params = p;
        params.bendRange = std::clamp (params.bendRange, 1, 48);
    }

    // 'in' ne contient que des Note On / Note Off. Le reste est géré par l'appelant.
    void process (const std::vector<Event>& in, int numSamples, std::vector<Event>& out)
    {
        out.clear();

        if (configDirty)
        {
            emitConfig (out);
            configDirty = false;
        }

        const int64_t blockStart = counter;

        for (const auto& e : in)
        {
            const int type = e.status & 0xF0;
            const int ch = e.status & 0x0F;

            if (type == 0x90 && e.d2 > 0)
                noteOn (e, ch, blockStart, out);
            else if (type == 0x80 || type == 0x90)
                noteOff (e, ch, blockStart, out);
        }

        // Ticks de contrôle (~250 Hz), alignés sur un compteur absolu
        const int tick = std::max (16, (int) (sampleRate * 0.004));
        const int64_t first = ((blockStart + tick - 1) / tick) * tick;

        for (int64_t t = first; t < blockStart + numSamples; t += tick)
        {
            const int off = (int) (t - blockStart);

            if (params.mode == Mode::MPE)
            {
                for (const auto& v : voices)
                    if (v.start <= t && t < v.end)
                        emitControls (v.outCh, compute (v, t - v.start), off, out, false);
            }
            else
            {
                const Voice* driver = nullptr;
                for (const auto& v : voices)
                    if (v.start <= t && t < v.end && (driver == nullptr || v.start >= driver->start))
                        driver = &v;

                if (driver != nullptr)
                    emitControls (driver->outCh, compute (*driver, t - driver->start), off, out, false);
            }
        }

        counter += numSamples;

        voices.erase (std::remove_if (voices.begin(), voices.end(),
                                      [this] (const Voice& v) { return v.end <= counter; }),
                      voices.end());
    }

private:
    static constexpr int64_t kHeld = std::numeric_limits<int64_t>::max();

    struct Voice
    {
        int note = 0, inCh = 0, outCh = 0, vel = 100;
        int64_t start = 0, end = kHeld;
        float phase = 0.f, rateScale = 1.f;
    };

    struct Shape { float approachSt, approachSec, vibCents, vibHz, vibDelaySec, pressure, timbre; };

    struct Controls { float bendSt; int pressure, expression, timbre; };

    static Shape shapeFor (Style s)
    {
        switch (s)
        {
            case Style::Mellow:     return { 0.3f, 0.090f, 15.f, 4.8f, 0.350f, 0.4f, 0.2f };
            case Style::Expressive: return { 1.0f, 0.080f, 40.f, 5.6f, 0.180f, 0.7f, 0.5f };
            case Style::Aggressive: return { 1.5f, 0.035f, 55.f, 6.5f, 0.120f, 0.9f, 0.7f };
            case Style::Natural:
            default:                return { 0.5f, 0.060f, 25.f, 5.2f, 0.250f, 0.5f, 0.3f };
        }
    }

    float rand01()
    {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        return (float) (rng & 0xFFFFFF) / (float) 0x1000000;
    }

    void invalidateAll()
    {
        for (int i = 0; i < 16; ++i)
            lastBend[i] = lastPress[i] = lastTimbre[i] = lastExpr[i] = -1;
    }

    void emitConfig (std::vector<Event>& out)
    {
        auto cc = [&] (int ch, int n, int v) { out.push_back ({ 0, (uint8_t) (0xB0 | ch), (uint8_t) n, (uint8_t) v }); };
        auto rpn = [&] (int ch, int lsb, int msbVal, int lsbVal)
        {
            cc (ch, 101, 0); cc (ch, 100, lsb); cc (ch, 6, msbVal);
            if (lsbVal >= 0) cc (ch, 38, lsbVal);
            cc (ch, 101, 127); cc (ch, 100, 127);
        };

        if (params.mode == Mode::MPE)
        {
            rpn (0, 6, 15, -1);                       // MCM : zone basse, 15 canaux membres
            for (int ch = 1; ch < 16; ++ch)
                rpn (ch, 0, params.bendRange, 0);     // pitch bend range par canal membre
        }
        else
        {
            rpn (0, 6, 0, -1);                        // MPE désactivé
            for (int ch = 0; ch < 16; ++ch)
                rpn (ch, 0, params.bendRange, 0);
        }
        invalidateAll();
    }

    int allocateChannel (int offset, std::vector<Event>& out)
    {
        for (int i = 0; i < 15; ++i)
        {
            const int ch = 1 + (nextMpeCh + i) % 15;
            bool busy = false;
            for (const auto& v : voices)
                if (v.end == kHeld && v.outCh == ch) { busy = true; break; }
            if (! busy)
            {
                nextMpeCh = (ch % 15);
                return ch;
            }
        }

        // Toutes occupées : on vole la plus ancienne
        Voice* oldest = nullptr;
        for (auto& v : voices)
            if (v.end == kHeld && (oldest == nullptr || v.start < oldest->start))
                oldest = &v;

        const int ch = oldest->outCh;
        out.push_back ({ offset, (uint8_t) (0x80 | ch), (uint8_t) oldest->note, 0 });
        oldest->end = counter;
        return ch;
    }

    void noteOn (const Event& e, int ch, int64_t blockStart, std::vector<Event>& out)
    {
        Voice v;
        v.note = e.d1;
        v.inCh = ch;
        v.start = blockStart + e.offset;
        v.phase = rand01() * 6.2831853f;
        v.rateScale = 1.f + (rand01() * 2.f - 1.f) * 0.08f * params.humanize;

        const int jitter = (int) std::lround ((rand01() * 2.f - 1.f) * params.humanize * 12.f);
        v.vel = std::clamp ((int) e.d2 + jitter, 1, 127);

        const bool mpe = params.mode == Mode::MPE;
        v.outCh = mpe ? allocateChannel (e.offset, out) : ch;

        emitControls (v.outCh, compute (v, 0), e.offset, out, mpe);
        out.push_back ({ e.offset, (uint8_t) (0x90 | v.outCh), (uint8_t) v.note, (uint8_t) v.vel });
        voices.push_back (v);
    }

    void noteOff (const Event& e, int ch, int64_t blockStart, std::vector<Event>& out)
    {
        Voice* found = nullptr;
        for (auto& v : voices)
            if (v.end == kHeld && v.inCh == ch && v.note == e.d1 && (found == nullptr || v.start < found->start))
                found = &v;

        if (found != nullptr)
        {
            found->end = blockStart + e.offset;
            out.push_back ({ e.offset, (uint8_t) (0x80 | found->outCh), e.d1, e.d2 });
        }
        else
        {
            out.push_back ({ e.offset, (uint8_t) (0x80 | ch), e.d1, e.d2 }); // protection contre notes bloquées
        }
    }

    Controls compute (const Voice& v, int64_t tSamples) const
    {
        const Shape s = shapeFor (params.style);
        const float I = params.intensity;
        const float t = (float) ((double) tSamples / sampleRate);

        const float x = std::clamp (t / s.approachSec, 0.f, 1.f);
        const float ease = x * x * (3.f - 2.f * x);
        const float bend = -(s.approachSt * I) * (1.f - ease);

        const float vt = t - s.vibDelaySec;
        const float vibRamp = vt > 0.f ? std::min (1.f, vt / 0.4f) : 0.f;
        const float lfo = std::sin (6.2831853f * s.vibHz * v.rateScale * vt + v.phase);
        const float vib = (s.vibCents * I / 100.f) * vibRamp * lfo;

        const float attack = 1.f - std::exp (-t / 0.15f);
        const float velF = 0.6f + 0.4f * (float) v.vel / 127.f;
        const float shape = std::clamp ((0.55f + 0.45f * attack) * (1.f + 0.12f * vibRamp * lfo) * velF, 0.f, 1.f);
        const float amount = std::clamp (s.pressure * I, 0.f, 1.f);

        Controls c;
        c.bendSt = bend + vib;
        c.pressure = (int) std::lround (127.f * amount * shape);
        c.expression = (int) std::lround (127.f * (1.f - 0.5f * amount * (1.f - shape)));
        c.timbre = (int) std::lround (127.f * std::clamp (s.timbre * I, 0.f, 1.f) * (1.f - std::exp (-t / 0.3f)));
        return c;
    }

    void emitControls (int ch, const Controls& c, int off, std::vector<Event>& out, bool force)
    {
        const int bend14 = std::clamp ((int) std::lround (8192.0 + (double) c.bendSt / params.bendRange * 8192.0), 0, 16383);
        if (force || bend14 != lastBend[ch])
        {
            out.push_back ({ off, (uint8_t) (0xE0 | ch), (uint8_t) (bend14 & 0x7F), (uint8_t) (bend14 >> 7) });
            lastBend[ch] = bend14;
        }

        if (params.mode == Mode::MPE)
        {
            if (force || c.pressure != lastPress[ch])
            {
                out.push_back ({ off, (uint8_t) (0xD0 | ch), (uint8_t) c.pressure, 0 });
                lastPress[ch] = c.pressure;
            }
            if (force || c.timbre != lastTimbre[ch])
            {
                out.push_back ({ off, (uint8_t) (0xB0 | ch), 74, (uint8_t) c.timbre });
                lastTimbre[ch] = c.timbre;
            }
        }
        else if (force || c.expression != lastExpr[ch])
        {
            out.push_back ({ off, (uint8_t) (0xB0 | ch), 11, (uint8_t) c.expression });
            lastExpr[ch] = c.expression;
        }
    }

    Params params;
    double sampleRate = 44100.0;
    int64_t counter = 0;
    std::vector<Voice> voices;
    int nextMpeCh = 0;
    bool configDirty = true;
    uint32_t rng = 0x9E3779B9u;
    int lastBend[16], lastPress[16], lastTimbre[16], lastExpr[16];
};
} // namespace expr
