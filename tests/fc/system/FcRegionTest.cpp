/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#include <gtest/gtest.h>

#include "qnemu/fc/FcRegion.h"

namespace qnemuTest
{

TEST(FcRegionTest, ParsesTokensAndFrameRates)
{
    EXPECT_EQ(qnemu::fcRegionFromString("ntsc"), qnemu::FcRegion::ntsc);
    EXPECT_EQ(qnemu::fcRegionFromString("PAL"), qnemu::FcRegion::pal);
    EXPECT_FALSE(qnemu::fcRegionFromString("fc").has_value());
    EXPECT_FALSE(qnemu::fcRegionFromString("auto").has_value());
    EXPECT_FALSE(qnemu::fcRegionFromString("dendy").has_value());
    EXPECT_NEAR(qnemu::fcFrameRate(qnemu::FcRegion::ntsc), 60.0988, 0.0001);
    EXPECT_NEAR(qnemu::fcFrameRate(qnemu::FcRegion::pal), 50.0070, 0.0001);
}

TEST(FcRegionTest, HeaderPreferenceAndOverridePrecedence)
{
    qnemu::NesHeader header;

    header.tvSystem = qnemu::NesTvSystem::unknown;
    EXPECT_EQ(qnemu::resolveFcRegion(header), qnemu::FcRegion::ntsc);
    header.tvSystem = qnemu::NesTvSystem::ntsc;
    EXPECT_EQ(qnemu::resolveFcRegion(header), qnemu::FcRegion::ntsc);
    header.tvSystem = qnemu::NesTvSystem::multiRegion;
    EXPECT_EQ(qnemu::resolveFcRegion(header), qnemu::FcRegion::ntsc);
    header.tvSystem = qnemu::NesTvSystem::pal;
    EXPECT_EQ(qnemu::resolveFcRegion(header), qnemu::FcRegion::pal);
    header.tvSystem = qnemu::NesTvSystem::dendy;
    EXPECT_EQ(qnemu::resolveFcRegion(header), qnemu::FcRegion::pal);

    // Settings preference overrides the header; "fc"/"auto" fall through.
    header.tvSystem = qnemu::NesTvSystem::ntsc;
    EXPECT_EQ(qnemu::resolveFcRegion(header, "pal"), qnemu::FcRegion::pal);
    EXPECT_EQ(qnemu::resolveFcRegion(header, "auto"), qnemu::FcRegion::ntsc);
    EXPECT_EQ(qnemu::resolveFcRegion(header, "", "fc"), qnemu::FcRegion::ntsc);

    // Explicit override wins over both.
    header.tvSystem = qnemu::NesTvSystem::pal;
    EXPECT_EQ(qnemu::resolveFcRegion(header, "pal", "ntsc"), qnemu::FcRegion::ntsc);
    header.tvSystem = qnemu::NesTvSystem::ntsc;
    EXPECT_EQ(qnemu::resolveFcRegion(header, "ntsc", "pal"), qnemu::FcRegion::pal);
}

}  // namespace qnemuTest
