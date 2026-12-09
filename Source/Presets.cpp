#include "StripProcessor.h"

// Werks-Presets: je Richtung eine Kategorie, darin die ganze Kette. Jedes Preset nennt für alle elf Module An/Aus
// (<id>_on) und weicht sonst nur vom Standard der Plugins ab (Werte in Anzeige-Einheit: dB, Hz, ms, s, Prozent 0..100,
// Auswahl als Index). Die Latenz-Parameter (Live | Aufnahme) stehen nie in einem Preset.
//
// Bezeichner der Module: dn Vocal Denoise, gate Vocal Gate, tune Tune, eq EQ 2, deess De-Esser, comp Vocal Compressor,
// sat Saturation 2, ens Ensemble, dly Delay 2, rvb Reverb 2, lim Vocal Limiter.
// EQ 2: b<n>_type 0 Glocke, 1 Low Shelf, 2 High Shelf, 3 Low Cut; b<n>_slope 2 = 18 dB/Okt.
// Saturation 2: bands 0 = ein Band, b1_style 0 Röhre, 1 Band, 2 Transistor. Reverb 2: roomtype 0 Halle, 1 Platte, 2 Raum.
namespace
{
    using V = pb::Preset::Value;

    /** An/Aus aller Module in Kettenreihenfolge (dn gate tune eq deess comp sat ens dly rvb lim). */
    std::vector<V> chainOn (const char* bits, std::vector<V> rest)
    {
        static const char* ids[] = { "dn_on", "gate_on", "tune_on", "eq_on", "deess_on", "comp_on",
                                     "sat_on", "ens_on", "dly_on", "rvb_on", "lim_on" };
        std::vector<V> v;
        for (int i = 0; i < 11; ++i)
            v.emplace_back (ids[i], bits[i] == '1' ? 1.0f : 0.0f);
        v.insert (v.end(), rest.begin(), rest.end());
        return v;
    }
}

std::vector<pb::Preset> StripProcessor::getFactoryPresets() const
{
    return {
        //--- Rap / Trap: präsent, stark komprimiert, Tune hart und schnell, kurzer Raum -------------------------------
        { "cat.rap", "preset.rapUpFront", chainOn ("01111110011", {
            { "gate_threshold", -50 }, { "gate_range", -30 },
            { "tune_speed", 2 }, { "tune_humanize", 0 },
            { "eq_b1_used", 1 }, { "eq_b1_type", 3 }, { "eq_b1_freq", 100 }, { "eq_b1_slope", 2 },
            { "eq_b2_used", 1 }, { "eq_b2_type", 0 }, { "eq_b2_freq", 350 }, { "eq_b2_gain", -2.5f }, { "eq_b2_q", 1.2f },
            { "eq_b3_used", 1 }, { "eq_b3_type", 0 }, { "eq_b3_freq", 3500 }, { "eq_b3_gain", 3 },
            { "eq_b4_used", 1 }, { "eq_b4_type", 2 }, { "eq_b4_freq", 10000 }, { "eq_b4_gain", 2.5f },
            { "deess_threshold", -34 }, { "deess_range", 8 },
            { "comp_threshold", -24 }, { "comp_ratio", 5 }, { "comp_attack", 3 }, { "comp_release", 60 }, { "comp_knee", 3 },
            { "sat_bands", 0 }, { "sat_b1_style", 0 }, { "sat_b1_drive", 25 },
            { "rvb_roomtype", 2 }, { "rvb_size", 25 }, { "rvb_decay", 0.6f }, { "rvb_predelay", 10 }, { "rvb_mix", 10 },
            { "lim_gain", 4 }, { "lim_ceiling", -1 } }) },

        { "cat.rap", "preset.trapHardTune", chainOn ("01111110111", {
            { "gate_threshold", -50 }, { "gate_range", -30 },
            { "tune_speed", 0 }, { "tune_humanize", 0 }, { "tune_tolerance", 0 },
            { "eq_b1_used", 1 }, { "eq_b1_type", 3 }, { "eq_b1_freq", 110 }, { "eq_b1_slope", 2 },
            { "eq_b2_used", 1 }, { "eq_b2_type", 0 }, { "eq_b2_freq", 4000 }, { "eq_b2_gain", 3.5f },
            { "eq_b3_used", 1 }, { "eq_b3_type", 2 }, { "eq_b3_freq", 11000 }, { "eq_b3_gain", 3 },
            { "deess_threshold", -36 }, { "deess_range", 9 },
            { "comp_threshold", -26 }, { "comp_ratio", 6 }, { "comp_attack", 2 }, { "comp_release", 50 }, { "comp_knee", 2 },
            { "sat_bands", 0 }, { "sat_b1_style", 1 }, { "sat_b1_drive", 30 },
            { "dly_timeL", 180 }, { "dly_feedback", 18 }, { "dly_mix", 10 }, { "dly_duck", 60 }, { "dly_highcut", 5000 },
            { "rvb_roomtype", 2 }, { "rvb_size", 30 }, { "rvb_decay", 0.8f }, { "rvb_predelay", 15 }, { "rvb_mix", 12 },
            { "lim_gain", 5 }, { "lim_ceiling", -1 } }) },

        { "cat.rap", "preset.rapAdlibs", chainOn ("01111111111", {
            { "gate_threshold", -48 }, { "gate_range", -35 },
            { "tune_speed", 0 }, { "tune_humanize", 0 },
            { "eq_b1_used", 1 }, { "eq_b1_type", 3 }, { "eq_b1_freq", 200 }, { "eq_b1_slope", 2 },
            { "eq_b2_used", 1 }, { "eq_b2_type", 0 }, { "eq_b2_freq", 2500 }, { "eq_b2_gain", 4 },
            { "eq_b3_used", 1 }, { "eq_b3_type", 4 }, { "eq_b3_freq", 12000 }, { "eq_b3_slope", 1 },
            { "deess_threshold", -34 }, { "deess_range", 8 },
            { "comp_threshold", -28 }, { "comp_ratio", 8 }, { "comp_attack", 2 }, { "comp_release", 45 }, { "comp_knee", 2 },
            { "sat_bands", 0 }, { "sat_b1_style", 2 }, { "sat_b1_drive", 45 },
            { "ens_voices", 1 }, { "ens_detune", 35 }, { "ens_spread", 90 }, { "ens_mix", 30 },
            { "dly_timeL", 250 }, { "dly_timeR", 375 }, { "dly_link", 0 }, { "dly_pingpong", 1 }, { "dly_feedback", 35 },
            { "dly_mix", 18 }, { "dly_duck", 40 }, { "dly_highcut", 4500 },
            { "rvb_roomtype", 1 }, { "rvb_decay", 1.2f }, { "rvb_predelay", 20 }, { "rvb_mix", 16 },
            { "lim_gain", 4 }, { "lim_ceiling", -1 } }) },

        //--- Pop / R&B: weich, glänzend, Hall und Delay, Tune natürlich, Ensemble für Breite ----------------------------
        { "cat.pop", "preset.popShine", chainOn ("01111111111", {
            { "gate_threshold", -55 }, { "gate_range", -20 },
            { "tune_speed", 45 }, { "tune_humanize", 40 },
            { "eq_b1_used", 1 }, { "eq_b1_type", 3 }, { "eq_b1_freq", 90 }, { "eq_b1_slope", 2 },
            { "eq_b2_used", 1 }, { "eq_b2_type", 0 }, { "eq_b2_freq", 300 }, { "eq_b2_gain", -2 }, { "eq_b2_q", 1.2f },
            { "eq_b3_used", 1 }, { "eq_b3_type", 0 }, { "eq_b3_freq", 4000 }, { "eq_b3_gain", 2 },
            { "eq_b4_used", 1 }, { "eq_b4_type", 2 }, { "eq_b4_freq", 12000 }, { "eq_b4_gain", 3.5f },
            { "deess_threshold", -32 }, { "deess_range", 7 },
            { "comp_threshold", -20 }, { "comp_ratio", 3.5f }, { "comp_attack", 8 }, { "comp_release", 100 },
            { "sat_bands", 0 }, { "sat_b1_style", 1 }, { "sat_b1_drive", 15 },
            { "ens_voices", 2 }, { "ens_detune", 30 }, { "ens_spread", 70 }, { "ens_mix", 22 },
            { "dly_timeL", 375 }, { "dly_pingpong", 1 }, { "dly_feedback", 30 }, { "dly_mix", 14 }, { "dly_duck", 60 },
            { "dly_highcut", 6000 },
            { "rvb_roomtype", 1 }, { "rvb_decay", 1.8f }, { "rvb_predelay", 30 }, { "rvb_mix", 20 }, { "rvb_ducking", 30 },
            { "lim_gain", 3 }, { "lim_ceiling", -1 } }) },

        { "cat.pop", "preset.rnbSmooth", chainOn ("01111111111", {
            { "gate_threshold", -55 }, { "gate_range", -20 },
            { "tune_speed", 60 }, { "tune_humanize", 60 },
            { "eq_b1_used", 1 }, { "eq_b1_type", 3 }, { "eq_b1_freq", 80 }, { "eq_b1_slope", 2 },
            { "eq_b2_used", 1 }, { "eq_b2_type", 1 }, { "eq_b2_freq", 180 }, { "eq_b2_gain", 1.5f },
            { "eq_b3_used", 1 }, { "eq_b3_type", 0 }, { "eq_b3_freq", 2800 }, { "eq_b3_gain", -1.5f }, { "eq_b3_q", 1.5f },
            { "eq_b4_used", 1 }, { "eq_b4_type", 2 }, { "eq_b4_freq", 11000 }, { "eq_b4_gain", 3 },
            { "deess_threshold", -30 }, { "deess_range", 6 },
            { "comp_threshold", -22 }, { "comp_ratio", 3 }, { "comp_attack", 12 }, { "comp_release", 150 }, { "comp_knee", 10 },
            { "comp_detect", 1 },
            { "sat_bands", 0 }, { "sat_b1_style", 0 }, { "sat_b1_drive", 12 },
            { "ens_voices", 2 }, { "ens_detune", 25 }, { "ens_spread", 80 }, { "ens_mix", 18 },
            { "dly_timeL", 500 }, { "dly_feedback", 28 }, { "dly_mix", 10 }, { "dly_duck", 65 }, { "dly_highcut", 5000 },
            { "rvb_roomtype", 0 }, { "rvb_decay", 2.4f }, { "rvb_predelay", 40 }, { "rvb_damping", 50 }, { "rvb_mix", 22 },
            { "rvb_ducking", 35 },
            { "lim_gain", 3 }, { "lim_ceiling", -1 } }) },

        { "cat.pop", "preset.popBallad", chainOn ("01111101111", {
            { "gate_threshold", -58 }, { "gate_range", -18 },
            { "tune_speed", 80 }, { "tune_humanize", 70 },
            { "eq_b1_used", 1 }, { "eq_b1_type", 3 }, { "eq_b1_freq", 80 }, { "eq_b1_slope", 2 },
            { "eq_b2_used", 1 }, { "eq_b2_type", 0 }, { "eq_b2_freq", 250 }, { "eq_b2_gain", -1.5f },
            { "eq_b3_used", 1 }, { "eq_b3_type", 2 }, { "eq_b3_freq", 10000 }, { "eq_b3_gain", 2.5f },
            { "deess_threshold", -30 }, { "deess_range", 6 },
            { "comp_threshold", -20 }, { "comp_ratio", 2.5f }, { "comp_attack", 15 }, { "comp_release", 180 }, { "comp_knee", 12 },
            { "comp_detect", 1 },
            { "ens_voices", 2 }, { "ens_detune", 20 }, { "ens_spread", 60 }, { "ens_mix", 15 },
            { "dly_timeL", 450 }, { "dly_feedback", 32 }, { "dly_mix", 12 }, { "dly_duck", 70 }, { "dly_highcut", 5000 },
            { "rvb_roomtype", 0 }, { "rvb_decay", 3.2f }, { "rvb_predelay", 45 }, { "rvb_mix", 26 }, { "rvb_ducking", 40 },
            { "lim_gain", 2 }, { "lim_ceiling", -1 } }) },

        //--- Rock / Live-Band: kräftig, etwas Sättigung, wenig Effekt ---------------------------------------------------
        { "cat.rock", "preset.rockPower", chainOn ("01011110111", {
            { "gate_threshold", -45 }, { "gate_range", -30 },
            { "eq_b1_used", 1 }, { "eq_b1_type", 3 }, { "eq_b1_freq", 100 }, { "eq_b1_slope", 2 },
            { "eq_b2_used", 1 }, { "eq_b2_type", 0 }, { "eq_b2_freq", 400 }, { "eq_b2_gain", -2 },
            { "eq_b3_used", 1 }, { "eq_b3_type", 0 }, { "eq_b3_freq", 2500 }, { "eq_b3_gain", 3 },
            { "deess_threshold", -32 }, { "deess_range", 6 },
            { "comp_threshold", -22 }, { "comp_ratio", 5 }, { "comp_attack", 5 }, { "comp_release", 80 }, { "comp_knee", 4 },
            { "sat_bands", 0 }, { "sat_b1_style", 0 }, { "sat_b1_drive", 35 },
            { "dly_timeL", 110 }, { "dly_feedback", 5 }, { "dly_mix", 8 }, { "dly_highcut", 4000 }, { "dly_lowcut", 200 },
            { "rvb_roomtype", 2 }, { "rvb_size", 35 }, { "rvb_decay", 0.9f }, { "rvb_mix", 8 },
            { "lim_gain", 4 }, { "lim_ceiling", -1 } }) },

        { "cat.rock", "preset.liveBand", chainOn ("01011110001", {
            { "gate_threshold", -40 }, { "gate_range", -25 }, { "gate_hold", 80 },
            { "eq_b1_used", 1 }, { "eq_b1_type", 3 }, { "eq_b1_freq", 120 }, { "eq_b1_slope", 3 },
            { "eq_b2_used", 1 }, { "eq_b2_type", 0 }, { "eq_b2_freq", 3000 }, { "eq_b2_gain", 2 },
            { "deess_threshold", -30 }, { "deess_range", 6 },
            { "comp_threshold", -20 }, { "comp_ratio", 4 }, { "comp_attack", 6 }, { "comp_release", 90 },
            { "sat_bands", 0 }, { "sat_b1_style", 1 }, { "sat_b1_drive", 20 },
            { "lim_gain", 2 }, { "lim_ceiling", -1 } }) },

        //--- Podcast / Sprache: sauber, Denoise an, ohne Tune, Hall und Delay -------------------------------------------
        { "cat.speech", "preset.podcastClean", chainOn ("11011100001", {
            { "dn_reduction", 15 }, { "dn_autolearn", 1 },
            { "gate_threshold", -50 }, { "gate_range", -20 }, { "gate_hold", 120 }, { "gate_release", 250 },
            { "eq_b1_used", 1 }, { "eq_b1_type", 3 }, { "eq_b1_freq", 80 }, { "eq_b1_slope", 2 },
            { "eq_b2_used", 1 }, { "eq_b2_type", 0 }, { "eq_b2_freq", 250 }, { "eq_b2_gain", -2 },
            { "eq_b3_used", 1 }, { "eq_b3_type", 0 }, { "eq_b3_freq", 3000 }, { "eq_b3_gain", 2 },
            { "deess_threshold", -30 }, { "deess_range", 6 },
            { "comp_threshold", -24 }, { "comp_ratio", 3 }, { "comp_attack", 10 }, { "comp_release", 150 }, { "comp_knee", 10 },
            { "comp_detect", 1 },
            { "lim_gain", 6 }, { "lim_ceiling", -1 } }) },

        { "cat.speech", "preset.radioVoice", chainOn ("11011110001", {
            { "dn_reduction", 18 }, { "dn_autolearn", 1 },
            { "gate_threshold", -48 }, { "gate_range", -25 }, { "gate_hold", 100 }, { "gate_release", 200 },
            { "eq_b1_used", 1 }, { "eq_b1_type", 3 }, { "eq_b1_freq", 70 }, { "eq_b1_slope", 2 },
            { "eq_b2_used", 1 }, { "eq_b2_type", 1 }, { "eq_b2_freq", 140 }, { "eq_b2_gain", 2.5f },
            { "eq_b3_used", 1 }, { "eq_b3_type", 0 }, { "eq_b3_freq", 3500 }, { "eq_b3_gain", 3 },
            { "deess_threshold", -32 }, { "deess_range", 8 },
            { "comp_threshold", -30 }, { "comp_ratio", 5 }, { "comp_attack", 2 }, { "comp_release", 100 }, { "comp_knee", 6 },
            { "sat_bands", 0 }, { "sat_b1_style", 1 }, { "sat_b1_drive", 15 },
            { "lim_gain", 8 }, { "lim_ceiling", -1 } }) },
    };
}
