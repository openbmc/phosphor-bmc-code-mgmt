#pragma once

#include <org/freedesktop/DBus/ObjectManager/common.hpp>
#include <phosphor-logging/lg2.hpp>
#include <sdbusplus/async.hpp>
#include <sdbusplus/async/context.hpp>

#include <optional>
#include <variant>

PHOSPHOR_LOG2_USING;

using ObjectManagerIntf =
    sdbusplus::common::org::freedesktop::d_bus::ObjectManager;
using ManagedObjectType = ObjectManagerIntf::get_managed_objects_t::return_type;
using InterfacesMap = ManagedObjectType::mapped_type;
using DbusPropertyMap = InterfacesMap::mapped_type;

template <typename T>
std::optional<T> getProp(const DbusPropertyMap& m, const std::string& key)
{
    if (auto it = m.find(key); it != m.end())
    {
        if (const auto* v = std::get_if<T>(&it->second))
        {
            return *v;
        }
    }
    return std::nullopt;
}

template <typename T>
sdbusplus::async::task<std::optional<T>> dbusGetRequiredProperty(
    sdbusplus::async::context& ctx, const std::string& service,
    const std::string& path, const std::string& intf,
    const std::string& property)
{
    auto client =
        sdbusplus::async::proxy().service(service).path(path).interface(
            "org.freedesktop.DBus.Properties");

    std::optional<T> opt = std::nullopt;
    try
    {
        std::variant<T> result =
            co_await client.call<std::variant<T>>(ctx, "Get", intf, property);

        opt = std::get<T>(result);
    }
    catch (std::exception& e)
    {
        error("Missing property {PROPERTY} on path {PATH}, interface {INTF}",
              "PROPERTY", property, "PATH", path, "INTF", intf);
    }
    co_return opt;
}
