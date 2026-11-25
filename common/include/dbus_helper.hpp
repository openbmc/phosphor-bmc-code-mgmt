#pragma once

#include <phosphor-logging/lg2.hpp>
#include <sdbusplus/async.hpp>
#include <sdbusplus/async/context.hpp>

#include <chrono>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

PHOSPHOR_LOG2_USING;

// The errors a service answers while it is too busy to reply or not yet on
// the bus. Entity-Manager can be too busy to answer for a while during its
// boot-time scans. Only these are retried; any other error fails at once.
inline bool isDbusTransientError(std::string_view name)
{
    return name == "org.freedesktop.DBus.Error.NoReply" ||
           name == "org.freedesktop.DBus.Error.Timeout" ||
           name == "org.freedesktop.DBus.Error.TimedOut" ||
           name == "org.freedesktop.DBus.Error.ServiceUnknown" ||
           name == "org.freedesktop.DBus.Error.NameHasNoOwner" ||
           name == "org.freedesktop.DBus.Error.LimitsExceeded";
}

// The errors that mean the object, interface or property does not exist.
// sd-bus answers a Get for an unknown interface or property of an existing
// object with UnknownProperty.
inline bool isDbusAbsentError(std::string_view name)
{
    return name == "org.freedesktop.DBus.Error.UnknownObject" ||
           name == "org.freedesktop.DBus.Error.UnknownInterface" ||
           name == "org.freedesktop.DBus.Error.UnknownProperty";
}

// How long transient errors are retried.
constexpr auto dbusTransientRetryWindow = std::chrono::seconds(120);
constexpr auto dbusTransientRetryDelay = std::chrono::seconds(2);

enum class DbusReadStatus
{
    ok,
    absent,    // the object, interface or property does not exist
    transient, // the service did not answer in time
    failed,    // any other error
};

template <typename T>
struct DbusRead
{
    std::optional<T> value;
    DbusReadStatus status = DbusReadStatus::failed;
    std::string error;
};

template <typename T>
sdbusplus::async::task<DbusRead<T>> dbusGetPropertyOnce(
    sdbusplus::async::context& ctx, const std::string& service,
    const std::string& path, const std::string& intf,
    const std::string& property)
{
    auto client =
        sdbusplus::async::proxy().service(service).path(path).interface(
            "org.freedesktop.DBus.Properties");

    DbusRead<T> result;
    try
    {
        std::variant<T> value =
            co_await client.call<std::variant<T>>(ctx, "Get", intf, property);
        result.value = std::get<T>(value);
        result.status = DbusReadStatus::ok;
    }
    catch (const sdbusplus::exception::exception& e)
    {
        result.error = e.what();
        if (isDbusAbsentError(e.name()))
        {
            result.status = DbusReadStatus::absent;
        }
        else if (isDbusTransientError(e.name()))
        {
            result.status = DbusReadStatus::transient;
        }
    }
    catch (const std::exception& e)
    {
        result.error = e.what();
    }
    co_return result;
}

// Read a property and retry transient errors until the deadline. The
// deadline is only checked before each retry; a call already in flight is not
// cut short. With the sdbusplus async event loop, a call to a service that
// does not answer can end later than the 25 s D-Bus timeout: the timeout is
// only handled when other bus traffic wakes the loop. Absent and failed reads
// are returned at once.
template <typename T>
sdbusplus::async::task<DbusRead<T>> dbusGetPropertyRetry(
    sdbusplus::async::context& ctx, const std::string& service,
    const std::string& path, const std::string& intf,
    const std::string& property, std::chrono::steady_clock::time_point deadline)
{
    DbusRead<T> result;
    for (int attempt = 1;; attempt++)
    {
        result =
            co_await dbusGetPropertyOnce<T>(ctx, service, path, intf, property);
        if (result.status != DbusReadStatus::transient)
        {
            if (result.status == DbusReadStatus::ok && attempt > 1)
            {
                info("Read {PROPERTY} on path {PATH}, interface {INTF} after "
                     "{ATTEMPTS} attempts",
                     "PROPERTY", property, "PATH", path, "INTF", intf,
                     "ATTEMPTS", attempt);
            }
            co_return result;
        }
        if (std::chrono::steady_clock::now() + dbusTransientRetryDelay >=
            deadline)
        {
            error("Property {PROPERTY} on path {PATH}, interface {INTF} "
                  "unreadable after {ATTEMPTS} attempts: {ERROR}",
                  "PROPERTY", property, "PATH", path, "INTF", intf, "ATTEMPTS",
                  attempt, "ERROR", result.error);
            co_return result;
        }
        if (attempt == 1)
        {
            warning("Reading {PROPERTY} on path {PATH}, interface {INTF} "
                    "failed, retrying: {ERROR}",
                    "PROPERTY", property, "PATH", path, "INTF", intf, "ERROR",
                    result.error);
        }
        co_await sdbusplus::async::sleep_for(ctx, dbusTransientRetryDelay);
    }
}

template <typename T>
sdbusplus::async::task<std::optional<T>> dbusGetRequiredProperty(
    sdbusplus::async::context& ctx, const std::string& service,
    const std::string& path, const std::string& intf,
    const std::string& property)
{
    DbusRead<T> result = co_await dbusGetPropertyRetry<T>(
        ctx, service, path, intf, property,
        std::chrono::steady_clock::now() + dbusTransientRetryWindow);

    if (result.status == DbusReadStatus::absent ||
        result.status == DbusReadStatus::failed)
    {
        error("Missing property {PROPERTY} on path {PATH}, interface {INTF}: "
              "{ERROR}",
              "PROPERTY", property, "PATH", path, "INTF", intf, "ERROR",
              result.error);
    }
    co_return result.value;
}
