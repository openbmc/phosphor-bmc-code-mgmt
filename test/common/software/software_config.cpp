
#include "common/include/software_config.hpp"

#include "../exampledevice/example_device.hpp"

#include <fcntl.h>
#include <inttypes.h>
#include <unistd.h>

#include <phosphor-logging/lg2.hpp>
#include <sdbusplus/async.hpp>

#include <gtest/gtest.h>

using namespace phosphor::software;
using namespace phosphor::software::config;
using namespace phosphor::software::example_device;

constexpr uint32_t vendorIANA = 0x0324;

constexpr const char* compatibleHardware =
    "com.ExampleCorp.Hardware.ExamplePlatform.ExampleDevice";
constexpr const char* exampleConfigName = "ExampleConfigName";
constexpr const char* exampleConfigType = "ExampleConfigType";
constexpr const char* exampleBaseInterface =
    "xyz.openbmc_project.Configuration.Example";

const std::string objPath =
    "/xyz/openbmc_project/inventory/system/board/ExampleBoard/ExampleDevice";

TEST(SoftwareConfig, ConfigCreate)
{
    SoftwareConfig config(objPath, vendorIANA, compatibleHardware,
                          exampleConfigType, exampleConfigName,
                          exampleBaseInterface, {});

    ASSERT_EQ(config.configName, exampleConfigName);
    ASSERT_EQ(config.configType, exampleConfigType);
}

TEST(SoftwareConfig, FailureCompatibleNoDot)
{
    try
    {
        SoftwareConfig config(objPath, vendorIANA, "comexamplesamplecorp",
                              exampleConfigType, exampleConfigName,
                              exampleBaseInterface, {});
        ASSERT_FALSE(true);
    }
    catch (std::exception& /*unused*/)
    {}
}

TEST(SoftwareConfig, FailureCompatibleInvalidChar)
{
    try
    {
        SoftwareConfig config(
            objPath, vendorIANA, std::string(compatibleHardware) + "#",
            exampleConfigType, exampleConfigName, exampleBaseInterface, {});
        ASSERT_FALSE(true);
    }
    catch (std::exception& /*unused*/)
    {}
}

TEST(SoftwareConfig, GetProperty)
{
    InterfacesMap mockInterfaces;
    DbusPropertyMap mockProperties;
    mockProperties["Bus"] = static_cast<uint64_t>(12);
    mockProperties["Name"] = std::string("TestDevice");
    mockInterfaces[exampleBaseInterface] = mockProperties;

    SoftwareConfig config(objPath, vendorIANA, compatibleHardware,
                          exampleConfigType, exampleConfigName,
                          exampleBaseInterface, mockInterfaces);

    auto bus = config.getProperty<uint64_t>("Bus");
    ASSERT_TRUE(bus.has_value());
    ASSERT_EQ(bus.value(), 12);

    auto name = config.getProperty<std::string>("Name");
    ASSERT_TRUE(name.has_value());
    ASSERT_EQ(name.value(), "TestDevice");

    // non-exist property
    auto missing = config.getProperty<uint64_t>("MissingKey");
    ASSERT_FALSE(missing.has_value());

    // wrong property type
    auto wrongType = config.getProperty<std::string>("Bus");
    ASSERT_FALSE(wrongType.has_value());
}

constexpr const char* confObjectIface =
    "xyz.openbmc_project.Configuration.Object";

// sorts after Configuration.Object
const std::string vrBaseIface = "xyz.openbmc_project.Configuration.XDPE1X2XX";
const std::string vrFwIface = vrBaseIface + ".FirmwareInfo";

static DbusPropertyMap baseProps(const std::string& type,
                                 const std::optional<std::string>& fwType)
{
    DbusPropertyMap props;
    props["Name"] = std::string(exampleConfigName);
    props["Type"] = type;
    if (fwType)
    {
        props["FirmwareType"] = *fwType;
    }
    return props;
}

static DbusPropertyMap fwInfoProps()
{
    DbusPropertyMap props;
    props["VendorIANA"] = static_cast<uint64_t>(vendorIANA);
    props["CompatibleHardware"] = std::string(compatibleHardware);
    return props;
}

class SupportedConfigTest : public testing::Test
{
  protected:
    SupportedConfigTest() : updater(ctx) {}
    ~SupportedConfigTest() noexcept override {}

    sdbusplus::async::context ctx;
    ExampleCodeUpdater updater;

  public:
    SupportedConfigTest(const SupportedConfigTest&) = delete;
    SupportedConfigTest(SupportedConfigTest&&) = delete;
    SupportedConfigTest& operator=(const SupportedConfigTest&) = delete;
    SupportedConfigTest& operator=(SupportedConfigTest&&) = delete;
};

// EM publishes Configuration.Object, without properties, on each object
TEST_F(SupportedConfigTest, ConfigObjectSortedFirst)
{
    InterfacesMap interfaces;
    interfaces[confObjectIface] = {};
    interfaces[vrBaseIface] = baseProps("XDPE1X2XX", "Example");
    interfaces[vrFwIface] = fwInfoProps();

    auto config = updater.getSupportedConfig(objPath, interfaces);

    ASSERT_TRUE(config.has_value());
    EXPECT_EQ(config->baseInterface, vrBaseIface);
    EXPECT_EQ(config->configType, "Example");
    EXPECT_EQ(config->configName, exampleConfigName);
}

// Entries sharing a name are published on one object
TEST_F(SupportedConfigTest, SharedObjectWithOtherEntry)
{
    InterfacesMap interfaces;
    interfaces["xyz.openbmc_project.Configuration.ADM1272"] =
        baseProps("ADM1272", std::nullopt);
    interfaces[confObjectIface] = {};
    interfaces[vrBaseIface] = baseProps("XDPE1X2XX", "Example");
    interfaces[vrFwIface] = fwInfoProps();

    auto config = updater.getSupportedConfig(objPath, interfaces);

    ASSERT_TRUE(config.has_value());
    EXPECT_EQ(config->baseInterface, vrBaseIface);
}

TEST_F(SupportedConfigTest, FallbackToType)
{
    InterfacesMap interfaces;
    interfaces[confObjectIface] = {};
    interfaces[exampleBaseInterface] = baseProps("Example", std::nullopt);
    interfaces[std::string(exampleBaseInterface) + ".FirmwareInfo"] =
        fwInfoProps();

    auto config = updater.getSupportedConfig(objPath, interfaces);

    ASSERT_TRUE(config.has_value());
    EXPECT_EQ(config->configType, "Example");
}

TEST_F(SupportedConfigTest, UnsupportedType)
{
    InterfacesMap interfaces;
    interfaces[confObjectIface] = {};
    interfaces[vrBaseIface] = baseProps("XDPE1X2XX", "Unsupported");
    interfaces[vrFwIface] = fwInfoProps();

    EXPECT_FALSE(updater.getSupportedConfig(objPath, interfaces).has_value());
}

TEST_F(SupportedConfigTest, MissingFirmwareInfo)
{
    InterfacesMap interfaces;
    interfaces[confObjectIface] = {};
    interfaces[vrBaseIface] = baseProps("XDPE1X2XX", "Example");

    EXPECT_FALSE(updater.getSupportedConfig(objPath, interfaces).has_value());
}

TEST_F(SupportedConfigTest, MissingBaseInterface)
{
    InterfacesMap interfaces;
    interfaces[confObjectIface] = {};
    interfaces[vrFwIface] = fwInfoProps();

    EXPECT_FALSE(updater.getSupportedConfig(objPath, interfaces).has_value());
}
