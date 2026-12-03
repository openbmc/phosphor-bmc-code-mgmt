#pragma once

#include "device.hpp"
#include "sdbusplus/async/match.hpp"

#include <boost/asio/steady_timer.hpp>
#include <phosphor-logging/lg2.hpp>
#include <sdbusplus/asio/connection.hpp>
#include <sdbusplus/asio/object_server.hpp>
#include <sdbusplus/async/context.hpp>
#include <sdbusplus/timer.hpp>

#include <set>
#include <string>
#include <unordered_map>

using namespace phosphor::software::config;
using namespace phosphor::software::device;

namespace phosphor::software::manager
{

// This is the base class for the code updater
// Every code updater can inherit from this
class SoftwareManager
{
  public:
    SoftwareManager(sdbusplus::async::context& ctx,
                    const std::string& serviceNameSuffix);

    // Fetches initial configuration from dbus and initializes devices.
    // This should be called once by a code updater at startup.
    sdbusplus::async::task<> initDevices();

    // Map of EM config object path to device.
    std::map<sdbusplus::object_path, std::unique_ptr<Device>> devices;

  protected:
    // This function receives a dbus name and object path for a single device,
    // which was configured.
    // The component code updater overrides this function and may create a
    // device instance internally, or reject the configuration as invalid.
    // @param service       The dbus name where our configuration is
    // @param config        The common configuration properties which are shared
    // by all devices.
    //                      Also includes the object path to fetch other
    //                      configuration properties.
    // @returns true        if the configuration was accepted
    virtual sdbusplus::async::task<bool> initDevice(
        const std::string& service, const sdbusplus::object_path& path,
        SoftwareConfig& config) = 0;

    virtual bool isSupported(const std::string& configType) = 0;

    // @returns the configuration of an EM object which carries firmware info
    //          for a device type this updater supports
    std::optional<SoftwareConfig> getSupportedConfig(
        const sdbusplus::object_path& objPath, InterfacesMap interfacesMap);

    std::string getBusName();

    sdbusplus::async::context& ctx;

  private:
    sdbusplus::async::task<void> handleInterfaceAdded(
        const std::string& service, const sdbusplus::object_path& path,
        SoftwareConfig config);

    sdbusplus::async::task<void> handleInterfaceAddedGuarded(
        const std::string& service, const std::string& path,
        SoftwareConfig config);

    sdbusplus::async::task<void> handleInterfaceRemoved(
        const sdbusplus::object_path& path);

    sdbusplus::async::task<void> interfaceAddedMatch();
    sdbusplus::async::task<void> interfaceRemovedMatch();

    std::optional<SoftwareConfig> collectConfigInterface(
        const sdbusplus::object_path& objPath, const std::string& interfaceName,
        DbusPropertyMap props);

    // DBus matches for interfaces added and interfaces removed
    sdbusplus::async::match configIntfAddedMatch;
    sdbusplus::async::match configIntfRemovedMatch;

    // the dbus name
    const std::string serviceName;

    sdbusplus::server::manager_t manager;

    friend Software;
    friend Device;

    std::set<sdbusplus::object_path> initializingPaths;

    std::unordered_map<sdbusplus::object_path, InterfacesMap> pendingInterfaces;
};

}; // namespace phosphor::software::manager
