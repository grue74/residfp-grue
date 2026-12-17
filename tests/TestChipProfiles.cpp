/*
 * This file is part of residfp-grue (libresidfp in the VICE fork vice-gsync).
 *
 *  Copyright (C) 2026 Jarkko Lehti
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 */

#include "utpp/utpp.h"

#include "../src/ChipProfiles.h"
#include "../src/SID.h"

#include <cstring>
#include <string>
#include <vector>

using namespace UnitTest;
using namespace reSIDfp;

namespace
{

// A short filtered tune: voice 1 pulse and voice 2 saw into the lowpass with
// resonance, the cutoff swept; samples at 48 kHz
std::vector<int16_t> render(reSIDfp::SID &sid)
{
    sid.setSamplingParameters(985248., DECIMATE, 48000.);
    sid.reset();
    const uint8_t regs[][2] = {
        { 0x18, 0x1f }, { 0x17, 0xf3 }, { 0x15, 0x00 }, { 0x16, 0x40 },
        { 0x00, 0x00 }, { 0x01, 0x08 }, { 0x02, 0x00 }, { 0x03, 0x08 },
        { 0x05, 0x09 }, { 0x06, 0xf0 }, { 0x04, 0x41 },
        { 0x07, 0x00 }, { 0x08, 0x0c }, { 0x0c, 0x09 }, { 0x0d, 0xf0 }, { 0x0b, 0x21 },
    };
    for (const auto &r : regs)
        sid.write(r[0], r[1]);
    std::vector<int16_t> out;
    int16_t buf[4096];
    for (int step = 0; step < 32; step++)
    {
        sid.write(0x16, static_cast<uint8_t>(step * 8));
        int n = sid.clock(20000, buf);
        out.insert(out.end(), buf, buf + n);
    }
    return out;
}

std::vector<int16_t> renderProfile(ChipModel model, const char *first, const char *name)
{
    reSIDfp::SID sid(true);
    sid.setChipModel(model);
    if (first != nullptr)
        applyChipProfile(sid, first);
    applyChipProfile(sid, name);
    return render(sid);
}

// Every "name=value" of a profile names a known setting: a typo in a row
// would otherwise be skipped silently, as VICE skips it
bool allNamesKnown(const char *values, ChipModel model)
{
    static const char *const known[] = {
        "SidResidFilterC1", "SidResidFilterC2", "SidResid6581DacRatio", "SidResid6581DacSlope",
        "SidResid6581VthOffset", "SidResid6581OpampLoad", "SidResid6581LeakLevel",
        "SidResid6581LeakEnv0", "SidResid6581Snake", "SidResid6581ResonanceQ",
        "SidResid6581WaveOffset", "SidResid6581DacSaturation", "SidResid6581VoiceRange",
        "SidResid6581VoiceDC", "SidResid6581SummerShift", "SidResid6581SummerSpread",
        "SidResid6581MixerSpread", "SidResid6581CurveK0", "SidResid6581CurveK1",
        "SidResid6581CurveK2", "SidResid6581CurveK3", "SidResid6581CurveK4",
        "SidResid6581CurveK5", "SidResid6581CurveK6", "SidResid6581CurveK7",
        "SidResid6581CurveK8", "SidResidResonanceStrength", "SidResid6581OpampGain",
        "SidResid6581VolumeDiv", "SidResid6581OutputStage", "SidResid6581OutputBody",
        "SidResid6581FilterCurve", "SidResid6581FilterRange",
        "SidResidCombinedWaveformStrength", "SidResid6581OldCaps",
    };
    static const char *const known8580[] = {
        "SidResid8580FilterCurve", "SidResid8580Resonance", "SidResid8580SwitchDC",
        "SidResid8580SampleLevel",
    };
    std::string s(values);
    std::size_t pos = 0;
    while (pos < s.size())
    {
        std::size_t end = s.find(';', pos);
        if (end == std::string::npos)
            end = s.size();
        const std::string item = s.substr(pos, end - pos);
        const std::string name = item.substr(0, item.find('='));
        bool found = false;
        if (model == CSG8580)
        {
            for (const char *k : known8580)
                found = found || name == k;
        }
        else
        {
            for (const char *k : known)
                found = found || name == k;
        }
        if (!found || item.find('=') == std::string::npos)
            return false;
        pos = end + 1;
    }
    return true;
}

} // namespace

SUITE(ChipProfiles)
{

TEST(TestLists)
{
    CHECK(chipProfileCount(MOS6581) >= 21);
    CHECK(chipProfileCount(CSG8580) == 6);
    for (ChipModel model : { MOS6581, CSG8580 })
    {
        for (std::size_t i = 0; i < chipProfileCount(model); i++)
        {
            const ChipProfile &p = chipProfile(model, i);
            CHECK(findChipProfile(model, p.name) == &p);    // names are unique
            CHECK(allNamesKnown(p.values, model));
        }
    }
    CHECK(findChipProfile(MOS6581, "6581R4AR 3488 grue") != nullptr);
    CHECK(findChipProfile(CSG8580, "6581R4AR 3488 grue") == nullptr);
    CHECK(findChipProfile(MOS6581, "no such chip") == nullptr);
    CHECK(chipProfile(CSG8580, 0).description != nullptr);
}

TEST(TestParse)
{
    const ChipSettings6581 stock = stockSettings6581();
    CHECK_EQUAL(500, stock.filterCurve);
    CHECK_EQUAL(2200, stock.dacRatio);
    CHECK_EQUAL(1, stock.dacSaturation);
    CHECK_EQUAL(1200, stock.volumeDiv);
    const ChipSettings6581 empty = parseChipSettings6581("");
    const ChipSettings6581 none = parseChipSettings6581(nullptr);
    CHECK(std::memcmp(&stock, &empty, sizeof stock) == 0);
    CHECK(std::memcmp(&stock, &none, sizeof stock) == 0);

    // clamped like VICE, unknown names and empty items skipped
    const ChipSettings6581 s = parseChipSettings6581(
        "SidResid6581DacRatio=9999;Nonsense=5;;SidResid6581CurveK3=-273;SidResid6581OldCaps=1");
    CHECK_EQUAL(2600, s.dacRatio);
    CHECK_EQUAL(-273, s.curveKnots[3]);
    CHECK_EQUAL(0, s.curveKnots[2]);
    CHECK_EQUAL(1, s.oldCaps);
    CHECK_EQUAL(stock.snake, s.snake);

    const ChipSettings8580 a = parseChipSettings8580(findChipProfile(CSG8580, "8580R5 0689 Rixa")->values);
    CHECK_EQUAL(552, a.filterCurve);
    CHECK_EQUAL(770, a.resonance);
    CHECK_EQUAL(-205, a.switchDc);
    CHECK_EQUAL(33, a.sampleLevel);
}

TEST(TestApply)
{
    reSIDfp::SID sid(true);
    sid.setChipModel(MOS6581);
    CHECK(!applyChipProfile(sid, "no such chip"));
    CHECK(applyChipProfile(sid, "6581R4AR 3488 grue"));
    CHECK(applyChipProfile(sid, ""));

    // a profile sounds the same whatever was applied before it
    const std::vector<int16_t> r4ar = renderProfile(MOS6581, nullptr, "6581R4AR 3488 grue");
    CHECK(r4ar == renderProfile(MOS6581, "6581 4383 Trurl SX-64", "6581R4AR 3488 grue"));
    const std::vector<int16_t> stock = renderProfile(MOS6581, nullptr, "");
    CHECK(stock == renderProfile(MOS6581, "6581R3 4885 Trurl", ""));
    CHECK(r4ar != stock);

    const std::vector<int16_t> dark = renderProfile(CSG8580, nullptr, "8580R5 0689 Rixa");
    CHECK(dark == renderProfile(CSG8580, "8580R5 1489 Trurl", "8580R5 0689 Rixa"));
    CHECK(dark != renderProfile(CSG8580, nullptr, "8580R5 1489 Trurl"));
}

}
