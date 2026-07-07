#include "../exampledevice/example_device.hpp"

#include <phosphor-logging/lg2.hpp>
#include <sdbusplus/asio/connection.hpp>
#include <sdbusplus/asio/object_server.hpp>
#include <sdbusplus/async.hpp>
#include <sdbusplus/server.hpp>
#include <xyz/openbmc_project/Association/Definitions/client.hpp>

#include <memory>

#include <gtest/gtest.h>

PHOSPHOR_LOG2_USING;

using namespace phosphor::software;
using namespace phosphor::software::example_device;

static const sdbusplus::object_path exampleEndpoint("/xyz/example_endpoint");

class SoftwareAssocTest : public testing::Test
{
  protected:
    SoftwareAssocTest() :
        exampleUpdater(ctx, true, "swVersion"),
        device(exampleUpdater.getDevice()),
        objPathCurrentSoftware(
            reinterpret_cast<ExampleSoftware*>(device->softwareCurrent.get())
                ->objectPath),
        busName(exampleUpdater.getBusName())
    {}
    ~SoftwareAssocTest() noexcept override {}

    sdbusplus::async::context ctx;
    ExampleCodeUpdater exampleUpdater;
    std::unique_ptr<ExampleDevice>& device;

    std::string objPathCurrentSoftware;

    std::string busName;

  public:
    SoftwareAssocTest(const SoftwareAssocTest&) = delete;
    SoftwareAssocTest(SoftwareAssocTest&&) = delete;
    SoftwareAssocTest& operator=(const SoftwareAssocTest&) = delete;
    SoftwareAssocTest& operator=(SoftwareAssocTest&&) = delete;
};

sdbusplus::async::task<> testSoftwareAssociationMissing(
    sdbusplus::async::context& ctx, const std::string& objPathCurrentSoftware,
    const std::string& busName)
{
    auto client =
        sdbusplus::client::xyz::openbmc_project::association::Definitions<>(ctx)
            .service(busName)
            .path(objPathCurrentSoftware);

    // by default there is one association ("configured_by") on the software
    try
    {
        auto res = co_await client.associations();
        EXPECT_EQ(res.size(), 1);
        EXPECT_EQ(std::get<0>(res[0]), "configured_by");
        EXPECT_EQ(std::get<1>(res[0]), "configures");
    }
    catch (std::exception& e)
    {
        error(e.what());
        EXPECT_TRUE(false);
    }

    ctx.request_stop();
    co_return;
}

TEST_F(SoftwareAssocTest, TestSoftwareAssociationMissing)
{
    ctx.spawn(
        testSoftwareAssociationMissing(ctx, objPathCurrentSoftware, busName));
    ctx.run();
}

sdbusplus::async::task<> testSoftwareAssociation(
    sdbusplus::async::context& ctx, std::unique_ptr<ExampleDevice>& device,
    const std::string& objPathCurrentSoftware, const std::string& busName,
    bool createRunningAssoc, std::string expectAssociation,
    std::string expectReverseAssociation)
{
    auto client =
        sdbusplus::client::xyz::openbmc_project::association::Definitions<>(ctx)
            .service(busName)
            .path(objPathCurrentSoftware);

    reinterpret_cast<ExampleSoftware*>(device->softwareCurrent.get())
        ->createInventoryAssociation(createRunningAssoc, exampleEndpoint);

    try
    {
        auto res = co_await client.associations();

        EXPECT_EQ(res.size(), 2);
        EXPECT_EQ(std::get<0>(res[0]), "configured_by");
        EXPECT_EQ(std::get<1>(res[0]), "configures");
        EXPECT_EQ(std::get<2>(res[0]), exampleInvObjPath);

        EXPECT_EQ(std::get<0>(res[1]), expectAssociation);
        EXPECT_EQ(std::get<1>(res[1]), expectReverseAssociation);
        EXPECT_EQ(std::get<2>(res[1]), exampleEndpoint);
    }
    catch (std::exception& e)
    {
        error(e.what());
        EXPECT_TRUE(false);
    }

    ctx.request_stop();
    co_return;
}

TEST_F(SoftwareAssocTest, TestSoftwareAssociationRunning)
{
    ctx.spawn(testSoftwareAssociation(ctx, device, objPathCurrentSoftware,
                                      busName, true, "ran_on", "running"));
    ctx.run();
}

TEST_F(SoftwareAssocTest, TestSoftwareAssociationActivating)
{
    ctx.spawn(
        testSoftwareAssociation(ctx, device, objPathCurrentSoftware, busName,
                                false, "activated_on", "activating"));
    ctx.run();
}
