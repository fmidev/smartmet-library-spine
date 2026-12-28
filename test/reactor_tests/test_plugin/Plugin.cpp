#include "Plugin.h"
#include "TableFormatterOptions.h"
#include "TableFormatterFactory.h"
#include <functional>
#include <sstream>
#include <json/json.h>

using namespace SmartMet::Plugin::Test;
namespace p = std::placeholders;

Plugin::Plugin(SmartMet::Spine::Reactor *theReactor, const char *theConfig)
    : test_engine(nullptr)
{
    if (theReactor->getRequiredAPIVersion() != SMARTMET_API_VERSION)
        throw Fmi::Exception(BCP, "Backend and Server API version mismatch");

    itsReactor = theReactor;
}

Plugin::~Plugin()
{
}

const std::string& Plugin::getPluginName() const
{
    static const std::string name = "Test";
    return name;
}

int Plugin::getRequiredAPIVersion() const
{
    return SMARTMET_API_VERSION;
}

bool Plugin::queryIsFast(const HTTP::Request& theRequest) const
{
    return true;
}

void Plugin::init()
{
    test_engine = itsReactor->getEngine<SmartMet::Engine::Test::Engine>("Test");
    if (std::abs(test_engine->testFunct(1.2) - std::sin(1.2)) > 1.0e-12) {
        throw std::runtime_error("Engine test function call result is incorrect");
    }

    if (!itsReactor->addContentHandler(this,
            Reactor::HandlerOptions("/test").Private(),
            [this](Reactor& theReactor,
                const HTTP::Request& theRequest,
                HTTP::Response& theResponse)
            {
                requestHandler(theReactor, theRequest, theResponse);
            }))
    {
        throw Fmi::Exception(BCP, "Failed to register test content handler (exact match)");
    }

    itsReactor->setNoMatchHandler(
        std::bind(&Plugin::nomatchHandler, this, p::_1, p::_2, p::_3),
        "nomatch");

    if (!itsReactor->addContentHandler(this,
            Reactor::HandlerOptions("/test_prefix").IsPrefix(true),
            [this](Reactor& theReactor,
                const HTTP::Request& theRequest,
                HTTP::Response& theResponse)
            {
                requestHandler(theReactor, theRequest, theResponse);
            }))
    {
        throw Fmi::Exception(BCP, "Failed to register test content handler (exact match)");
    }

    if (!itsReactor->addContentHandler(this,
            Reactor::HandlerOptions("/uri-map").Private(true),
            [this](Reactor& theReactor,
                const HTTP::Request& theRequest,
                HTTP::Response& theResponse)
            {
                requestHandler2(theReactor, theRequest, theResponse);
            }))
    {
        throw Fmi::Exception(BCP, "Failed to register test content handler (exact match)");
    }

    if (!itsReactor->addAdminBoolRequestHandler(
        this,
        "testFail",
        Reactor::AdminRequestAccess::Public,
        [](Reactor&, const HTTP::Request&) -> bool { return false; },
        "Failing bool admin handler"))
    {
        throw Fmi::Exception(BCP, "Failed to register test content handler");
    }

    if (!itsReactor->addAdminBoolRequestHandler(
        this,
        "testOK",
        Reactor::AdminRequestAccess::Public,
        [](Reactor&, const HTTP::Request&) -> bool { return true; }, "Failing OK admin handler"))
    {
        throw Fmi::Exception(BCP, "Failed to register test content handler");
    }

    // Add custom no-match admin handler
    itsReactor->addNoMatchAdminRequestHandler(
        std::bind(&Plugin::adminNoMatchHandler, this, p::_1, p::_2, p::_3));

}

void Plugin::shutdown()
{
    // Uncomment for checking reactor shutdown timeeot handling
    // Do NOT commit to GitHub uncommented
    //sleep(60);
}

void Plugin::requestHandler(
    Reactor& theReactor,
    const HTTP::Request& theRequest,
    HTTP::Response& theResponse)
{
    (void) theReactor;
    try
    {
        // fail=1 tests an error response, handled like the plugins handle their errors
        if (theRequest.getParameter("fail"))
            throw Fmi::Exception(BCP, "Requested failure").addParameter("URI", theRequest.getURI());
        // image=N returns a gray image whose first pixel has the value N, for testing the image
        // comparison of smartmet-plugin-test. square=M adds a black square of M x M pixels.
        if (const auto value = theRequest.getParameter("image"))
        {
            const auto square = theRequest.getParameter("square");
            const int size = square ? std::stoi(*square) : 0;
            std::string image = "P2 100 100 255\n" + *value + "\n";
            for (int i = 1; i < 100 * 100; i++)
                image += (i / 100 < size && i % 100 < size ? "0\n" : "128\n");
            theResponse.setStatus(HTTP::Status::ok);
            theResponse.setHeader("Content-Type", "image/x-portable-graymap");
            theResponse.setContent(image);
            return;
        }
        theResponse.setContent(dump_params(theRequest));
    }
    catch (...)
    {
        Fmi::Exception ex(BCP, "Request processing exception!", nullptr);
        ex.printError();
        theResponse.setStatus(HTTP::Status::bad_request);
        theResponse.setContent("Request failed\n");
    }
}

void Plugin::requestHandler2(
    Reactor& theReactor,
    const HTTP::Request& theRequest,
    HTTP::Response& theResponse)
{
    (void) theReactor;
    std::ostringstream content;
    const auto uri_map = theReactor.getURIMap();
    for (const auto& item : uri_map) {
        content << item.first << " --> " << item.second << std::endl;
    }
    theResponse.setContent(content.str());
}

void Plugin::nomatchHandler(
    Reactor&,
    const HTTP::Request&,
    HTTP::Response& theResponse)
{
    theResponse.setContent("No match handler called\n");
    theResponse.setStatus(HTTP::Status::accepted);
}

void Plugin::adminNoMatchHandler(
    Reactor&,
    const HTTP::Request& theRequest,
    HTTP::Response& theResponse)
{
    // Build response showing the 'what' parameter and other parameters
    std::ostringstream content;
    content << "Custom admin handler: ";

    const auto what = theRequest.getParameter("what");
    if (what)
    {
        content << "what=" << *what;
    }

    // Add other parameters
    const auto params = theRequest.getParameterMap();
    for (const auto& param : params)
    {
        if (param.first != "what")
        {
            content << ", " << param.first << "=" << param.second;
        }
    }
    content << "\n";

    theResponse.setContent(content.str());
    theResponse.setStatus(HTTP::Status::ok);
}

std::string SmartMet::Plugin::Test::Plugin::dump_params(const HTTP::Request& theRequest) const
{
    const auto params = theRequest.getParameterMap();
    Json::Value result;
    std::set<std::string> names;
    for (const auto& item : params) { names.insert(item.first); }
    for (const auto& name : names) {
        const auto& values = theRequest.getParameterList(name);
        if (values.empty()) {
            result["params"][name] = Json::nullValue;
        } else if (values.size() == 1) {
            result["params"][name] = *values.begin();
        } else {
            for (std::size_t i = 0; i < values.size(); i++) {
                result["params"][name][int(i)] = values[i];
            }
        }
    }
    result["content"] = theRequest.getContent();
    result["method"] = theRequest.getMethodString();
    result["URI"] = theRequest.getURI();
    return result.toStyledString();
}

extern "C" SmartMetPlugin *create(SmartMet::Spine::Reactor *them, const char *config)
{
  return new SmartMet::Plugin::Test::Plugin(them, config);
}

extern "C" void destroy(SmartMetPlugin *us)
{
  // This will call 'Plugin::~Plugin()' since the destructor is virtual
  delete us;
}
