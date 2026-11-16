#include "../Source/ExpressionEngine.h"
#include <cassert>
#include <cstdio>

using namespace expr;

static int bendAt(const std::vector<Event>& o, int i) { return o[i].d1 | (o[i].d2 << 7); }

int main()
{
    const double sr = 48000.0;
    const int block = 512;

    // ---- Mode Standard ----
    {
        Engine e; Params p; p.humanize = 0.f; e.prepare(sr); e.setParams(p);
        std::vector<Event> in, out, all;
        in.push_back({ 100, 0x90, 60, 100 });
        int maxBend = 0, minBend = 99999; bool sawNoteOn = false; int firstBend = -1;
        for (int b = 0; b < 400; ++b) // ~4.2 s
        {
            if (b == 300) { in.clear(); in.push_back({ 10, 0x80, 60, 0 }); }
            e.process(in, block, out);
            in.clear();
            for (auto& ev : out)
            {
                if ((ev.status & 0xF0) == 0x90) { sawNoteOn = true; assert(firstBend >= 0 && "bend must precede note-on"); }
                if ((ev.status & 0xF0) == 0xE0)
                {
                    int v = bendAt({ev}, 0);
                    if (firstBend < 0) firstBend = v;
                    if (b > 100) { maxBend = std::max(maxBend, v); minBend = std::min(minBend, v); }
                }
            }
        }
        assert(sawNoteOn);
        assert(firstBend < 8192 && "approach starts below pitch");
        assert(maxBend > 8192 && minBend < 8192 && "vibrato oscillates around centre");
        std::printf("Standard OK: first bend=%d, vib range=[%d..%d]\n", firstBend, minBend, maxBend);
    }

    // ---- Mode MPE : canaux distincts ----
    {
        Engine e; Params p; p.mode = Mode::MPE; p.bendRange = 48; e.prepare(sr); e.setParams(p);
        std::vector<Event> in, out;
        in.push_back({ 0, 0x90, 60, 100 }); in.push_back({ 0, 0x90, 64, 100 }); in.push_back({ 0, 0x90, 67, 100 });
        e.process(in, block, out);
        int chs[3], n = 0;
        for (auto& ev : out) if ((ev.status & 0xF0) == 0x90) chs[n++] = ev.status & 0x0F;
        assert(n == 3 && chs[0] != chs[1] && chs[1] != chs[2] && chs[0] != chs[2]);
        for (int i = 0; i < 3; ++i) assert(chs[i] >= 1);
        // note-off va sur le même canal
        in.clear(); in.push_back({ 5, 0x80, 64, 0 });
        e.process(in, block, out);
        bool ok = false;
        for (auto& ev : out) if ((ev.status & 0xF0) == 0x80 && (ev.status & 0x0F) == chs[1]) ok = true;
        assert(ok);
        std::printf("MPE OK: channels %d,%d,%d\n", chs[0] + 1, chs[1] + 1, chs[2] + 1);
    }

    // ---- Intensité 0 : bend neutre ----
    {
        Engine e; Params p; p.intensity = 0.f; p.humanize = 0.f; e.prepare(sr); e.setParams(p);
        std::vector<Event> in{ { 0, 0x90, 60, 100 } }, out;
        for (int b = 0; b < 100; ++b)
        {
            e.process(in, block, out); in.clear();
            for (auto& ev : out) if ((ev.status & 0xF0) == 0xE0) assert(bendAt({ev}, 0) == 8192);
        }
        std::printf("Intensity 0 OK\n");
    }
    std::printf("ALL TESTS PASSED\n");
}
