#include "Processors/PluginManager/OpenEphysPlugin.h"
#include "UI/PluginInstaller.h"
#include "gtest/gtest.h"

namespace
{
String makeApiVersion (const String& semver)
{
    return semver + "-API" + String (PLUGIN_API_VER);
}
} // namespace

TEST (PluginInstallerTests, SemanticVersionComparisonOrdersPrereleasesBeforeFinalRelease)
{
    EXPECT_LT (PluginInstaller::comparePluginVersions (makeApiVersion ("1.0.0-dev"), makeApiVersion ("1.0.0-alpha")), 0);
    EXPECT_LT (PluginInstaller::comparePluginVersions (makeApiVersion ("1.0.0-alpha"), makeApiVersion ("1.0.0-beta")), 0);
    EXPECT_LT (PluginInstaller::comparePluginVersions (makeApiVersion ("1.0.0-beta"), makeApiVersion ("1.0.0-beta.1")), 0);
    EXPECT_LT (PluginInstaller::comparePluginVersions (makeApiVersion ("1.0.0-beta.1"), makeApiVersion ("1.0.0-rc.1")), 0);
    EXPECT_LT (PluginInstaller::comparePluginVersions (makeApiVersion ("1.0.0-rc.1"), makeApiVersion ("1.0.0-rc.2")), 0);
    EXPECT_LT (PluginInstaller::comparePluginVersions (makeApiVersion ("1.0.0-rc.2"), makeApiVersion ("1.0.0-rc.10")), 0);
    EXPECT_LT (PluginInstaller::comparePluginVersions (makeApiVersion ("1.0.0-rc.10"), makeApiVersion ("1.0.0")), 0);

    EXPECT_GT (PluginInstaller::comparePluginVersions (makeApiVersion ("2.1.1-beta"), makeApiVersion ("2.1.0")), 0);
    EXPECT_GT (PluginInstaller::comparePluginVersions (makeApiVersion ("1.10.0"), makeApiVersion ("1.2.0")), 0);

    // Case-insensitive pre-release tag matching and ordering
    EXPECT_EQ (PluginInstaller::comparePluginVersions (makeApiVersion ("1.0.0-rc.1"), makeApiVersion ("1.0.0-RC.1")), 0);
    EXPECT_EQ (PluginInstaller::comparePluginVersions (makeApiVersion ("1.0.0-RC1"), makeApiVersion ("1.0.0-rc.1")), 0);
    EXPECT_EQ (PluginInstaller::comparePluginVersions (makeApiVersion ("1.0.0RC1"), makeApiVersion ("1.0.0-rc.1")), 0);
    EXPECT_EQ (PluginInstaller::comparePluginVersions (makeApiVersion ("2.1.1-BETA"), makeApiVersion ("2.1.1-beta")), 0);
    EXPECT_EQ (PluginInstaller::comparePluginVersions (makeApiVersion ("1.0.0-Alpha.2"), makeApiVersion ("1.0.0-alpha.2")), 0);
    EXPECT_EQ (PluginInstaller::comparePluginVersions (makeApiVersion ("1.0.0-DEV"), makeApiVersion ("1.0.0-dev")), 0);
    EXPECT_LT (PluginInstaller::comparePluginVersions (makeApiVersion ("1.0.0-DEV"), makeApiVersion ("1.0.0-Alpha")), 0);
    EXPECT_LT (PluginInstaller::comparePluginVersions (makeApiVersion ("1.0.0-Alpha"), makeApiVersion ("1.0.0-BETA")), 0);
    EXPECT_LT (PluginInstaller::comparePluginVersions (makeApiVersion ("1.0.0-BETA"), makeApiVersion ("1.0.0-RC1")), 0);
    EXPECT_LT (PluginInstaller::comparePluginVersions (makeApiVersion ("1.0.0-RC1"), makeApiVersion ("1.0.0-rc.2")), 0);
    EXPECT_LT (PluginInstaller::comparePluginVersions (makeApiVersion ("1.0.0-RC10"), makeApiVersion ("1.0.0")), 0);
}
