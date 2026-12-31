// Puente para la maqueta: el mismo Core del VST3 compilado a WebAssembly.
#include "Core.h"
#include MAT_CORE_HEADER
#include <cstdio>
#include <string>
using Core = MAT_CORE;
static float params[16], meters[mat::numMeters];
static mat::Bar bars[mat::numBars];
static std::vector<float> left, right, trace;
static std::string json;

extern "C"
{
float* paramPtr() { return params; }
float* meterPtr() { return meters; }
float* barPtr()   { Core::bars (params, meters, bars); return &bars[0].lo; }
float* leftPtr()  { return left.data(); }
float* rightPtr() { return right.data(); }
float* tracePtr() { return trace.data(); }
void resize (int n) { left.resize ((size_t) n); right.resize ((size_t) n); }

// Pasa el bucle dos veces y entrega la segunda, para que las colas empalmen.
void render (int n, double sr, double bpm)
{
    mat::Engine<Core> e;
    for (int i = 0; i < mat::count (Core::params); ++i) e.setParam (i, params[i]);
    e.prepare (sr);
    const std::vector<float> l = left, r = right;
    trace.assign ((size_t) (n / 512 + 1) * mat::numMeters, 0);
    for (int pass = 0; pass < 2; ++pass)
    {
        left = l; right = r;
        for (int at = 0; at < n; at += 512)
        {
            e.process (left.data() + at, right.data() + at, std::min (512, n - at), { bpm, at * bpm / (60 * sr) });
            for (int i = 0; i < mat::numMeters; ++i) trace[(size_t) (at / 512 * mat::numMeters + i)] = e.core.meters[i];
        }
    }
}

const char* describe()
{
    static Core core;
    std::copy (core.meters, core.meters + mat::numMeters, meters);
    auto num = [] (float v) { char b[32]; std::snprintf (b, sizeof b, "%g", (double) v); return std::string (b); };
    auto str = [] (const char* s) { return "\"" + std::string (s) + "\""; };
    json = "{\"name\":" + str (MAT_NAME) + ",\"caption\":" + str (Core::caption) + ",\"tempo\":" + (Core::usesTempo ? "true" : "false") + ",\"theme\":[";
    char c[64]; std::snprintf (c, sizeof c, "\"#%06x\",\"#%06x\",\"#%06x\"]", (unsigned) (Core::theme.chassis & 0xffffff), (unsigned) (Core::theme.night & 0xffffff), (unsigned) (Core::theme.pale & 0xffffff));
    json += c; json += ",\"params\":[";
    for (auto& p : Core::params)
        json += "{\"id\":" + str (p.id) + ",\"name\":" + str (p.name) + ",\"unit\":" + num ((float) (int) p.unit) + ",\"min\":" + num (p.min) + ",\"max\":" + num (p.max)
              + ",\"def\":" + num (p.def) + ",\"help\":" + str (p.help) + ",\"choices\":" + str (p.choices) + "},";
    json.back() = ']'; json += ",\"presets\":[";
    for (auto& p : Core::presets)
    {
        json += "[" + str (p.name);
        for (int i = 0; i < mat::count (Core::params); ++i) json += "," + num (p.values[i]);
        json += "],";
    }
    json.back() = ']'; json += ",\"ticks\":[";
    for (auto& t : Core::ticks) json += "[" + num (t.pos) + "," + str (t.text) + "],";
    json.back() = ']'; json += "}";
    return json.c_str();
}
}
