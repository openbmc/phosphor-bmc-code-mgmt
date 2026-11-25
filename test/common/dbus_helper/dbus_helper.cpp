#include "common/include/dbus_helper.hpp"

#include <gtest/gtest.h>

TEST(DbusHelper, TransientErrorsAreRetried)
{
    EXPECT_TRUE(isDbusTransientError("org.freedesktop.DBus.Error.NoReply"));
    EXPECT_TRUE(isDbusTransientError("org.freedesktop.DBus.Error.Timeout"));
    EXPECT_TRUE(isDbusTransientError("org.freedesktop.DBus.Error.TimedOut"));
    EXPECT_TRUE(
        isDbusTransientError("org.freedesktop.DBus.Error.ServiceUnknown"));
    EXPECT_TRUE(
        isDbusTransientError("org.freedesktop.DBus.Error.NameHasNoOwner"));
    EXPECT_TRUE(
        isDbusTransientError("org.freedesktop.DBus.Error.LimitsExceeded"));
}

TEST(DbusHelper, AbsentErrorsAreNotRetried)
{
    for (const auto* name : {"org.freedesktop.DBus.Error.UnknownObject",
                             "org.freedesktop.DBus.Error.UnknownInterface",
                             "org.freedesktop.DBus.Error.UnknownProperty"})
    {
        EXPECT_TRUE(isDbusAbsentError(name)) << name;
        EXPECT_FALSE(isDbusTransientError(name)) << name;
    }
}

TEST(DbusHelper, PermanentErrorsAreNeitherAbsentNorTransient)
{
    for (const auto* name : {"org.freedesktop.DBus.Error.AccessDenied",
                             "org.freedesktop.DBus.Error.UnknownMethod",
                             "org.freedesktop.DBus.Error.NotSupported",
                             "org.freedesktop.DBus.Error.InvalidArgs"})
    {
        EXPECT_FALSE(isDbusAbsentError(name)) << name;
        EXPECT_FALSE(isDbusTransientError(name)) << name;
    }
}
