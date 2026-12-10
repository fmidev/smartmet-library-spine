#include "ConfigTools.h"
#include <macgyver/Base64.h>
#include <macgyver/Exception.h>
#include <macgyver/StringConversion.h>
#include <openssl/evp.h>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <limits>
#include <memory>

namespace
{

void sha256_update(EVP_MD_CTX* ctx, const void* data, std::size_t len)
{
  EVP_DigestUpdate(ctx, data, len);
}

void sha256_update(EVP_MD_CTX* ctx, const std::string& str)
{
  sha256_update(ctx, str.data(), str.size());
}

template <typename T>
void sha256_update_value(EVP_MD_CTX* ctx, const T& value)
{
  sha256_update(ctx, &value, sizeof(value));
}

void sha256_update_setting(EVP_MD_CTX* ctx, const libconfig::Setting& setting)
{
  const std::string path = setting.getPath();
  sha256_update(ctx, path);

  const int type = setting.getType();
  sha256_update_value(ctx, type);

  switch (type)
  {
    case libconfig::Setting::TypeInt:
    {
      const int value = setting;
      sha256_update_value(ctx, value);
      break;
    }
    case libconfig::Setting::TypeInt64:
    {
      const long long value = setting;
      sha256_update_value(ctx, value);
      break;
    }
    case libconfig::Setting::TypeFloat:
    {
      const double value = setting;
      sha256_update_value(ctx, value);
      break;
    }
    case libconfig::Setting::TypeString:
    {
      const char* value = setting;
      sha256_update(ctx, value, std::strlen(value));
      break;
    }
    case libconfig::Setting::TypeBoolean:
    {
      const bool value = setting;
      sha256_update_value(ctx, value);
      break;
    }
    case libconfig::Setting::TypeGroup:
    case libconfig::Setting::TypeList:
    case libconfig::Setting::TypeArray:
    {
      const int len = setting.getLength();
      sha256_update_value(ctx, len);
      for (int i = 0; i < len; i++)
        sha256_update_setting(ctx, setting[i]);
      break;
    }
    default:
      break;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Find a setting, preferring a host specific override if one exists
 *
 * Returns nullptr if the setting does not exist at all.
 */
// ----------------------------------------------------------------------

const libconfig::Setting* find_host_setting(const libconfig::Config& theConfig,
                                            const std::string& theVariable)
{
  if (theConfig.exists("overrides"))
  {
    const std::string hostname = boost::asio::ip::host_name();

    const libconfig::Setting& overrides = theConfig.lookup("overrides");
    for (int i = 0; i < overrides.getLength(); i++)
    {
      const libconfig::Setting& trial_hosts = overrides[i]["name"];
      for (int j = 0; j < trial_hosts.getLength(); j++)
      {
        const std::string trial_host = trial_hosts[j];
        // Does the start of the host name match and there is a value for the setting?
        if (boost::algorithm::istarts_with(hostname, trial_host))
        {
          const std::string path = "overrides.[" + std::to_string(i) + "]." + theVariable;
          if (theConfig.exists(path))
            return &theConfig.lookup(path);
        }
      }
    }
  }

  if (theConfig.exists(theVariable))
    return &theConfig.lookup(theVariable);

  return nullptr;
}

}  // anonymous namespace

namespace SmartMet
{
namespace Spine
{
// ----------------------------------------------------------------------
/*!
 * \brief Fix a path value setting
 */
// ----------------------------------------------------------------------

namespace
{
// Make the value relative to the file the setting was read from
bool fixPathSetting(const libconfig::Setting& theSetting, std::string& theValue)
{
  if (theValue.empty())
    return false;

  if (theValue[0] == '/')
    return true;

  std::filesystem::path p{theSetting.getSourceFile()};
  auto prefix = p.parent_path().string();

  // prevent "f.conf" from being expanded to "/f.conf"
  if (!prefix.empty())
    theValue = prefix + "/" + theValue;

  return true;
}

bool fixPathSetting(const libconfig::Config& theConfig,
                    std::string& theValue,
                    const std::string& theVariable)
{
  if (theValue.empty())
    return false;

  if (theValue[0] == '/')
    return true;

  return fixPathSetting(theConfig.lookup(theVariable), theValue);
}
// Value of a variable from the configuration or the environment
std::string variable_value(const libconfig::Config& theConfig,
                           const std::string& var,
                           const std::string& varname)
{
  std::string varValue;

  // Searching a value for the variable but do not allow USER=$(USER)
  if (var != varname && theConfig.exists(var))
  {
    const auto& setting = theConfig.lookup(var);
    if (setting.getType() != libconfig::Setting::TypeString)
      throw Fmi::Exception(BCP, "Value for setting " + var + " must be a string");
    varValue = setting.c_str();
  }
  else
  {
    // Variable not defined in the configuration file. Maybe it is an environment variable

    // This is too secure for developers wanting for example access to $HOME to use their
    // own configuration files. Static analyzers may complain about this.
    // char* env = secure_getenv(var.c_str());

    char* env = getenv(var.c_str());
    if (env == nullptr)
    {
      throw Fmi::Exception(BCP, "Unknown variable name!").addParameter("VariableName", var);
    }

    varValue = env;
  }
  return varValue;
}

// Expand the $(name) variables in the value of the named setting
std::string expand_string_variables(const libconfig::Config& theConfig,
                                    const std::string& varname,
                                    std::string val)
{
  std::size_t p1 = 0;
  while (p1 != std::string::npos)
  {
    p1 = val.find("$(");
    if (p1 == std::string::npos)
      break;

    std::size_t p2 = val.find(')', p1 + 1);
    if (p2 == std::string::npos)
    {
      throw Fmi::Exception(BCP, "Expecting the character ')' at the end of the variable name!")
          .addParameter("Value", val);
    }

    std::string var = val.substr(p1 + 2, p2 - p1 - 2);
    std::string varValue = variable_value(theConfig, var, varname);

    std::string newVal = val.substr(0, p1) + varValue + val.substr(p2 + 1);
    val = newVal;
  }
  return val;
}
}  // namespace


// ----------------------------------------------------------------------
/*!
 * \brief Lookup a path setting
 */
// ----------------------------------------------------------------------

bool lookupPathSetting(const libconfig::Config& theConfig,
                       std::string& theValue,
                       const std::string& theVariable)
{
  if (!theConfig.lookupValue(theVariable, theValue))
    return false;
  return fixPathSetting(theConfig, theValue, theVariable);
}

// ----------------------------------------------------------------------
/*!
 * \brief Lookup a config path setting
 */
// ----------------------------------------------------------------------

bool lookupConfigSetting(const libconfig::Config& theConfig,
                         std::string& theValue,
                         const std::string& theVariable)
{
  std::string configvar = theVariable + ".configfile";

  // The value may come from a host specific override, and is then relative to its file.
  // There may be no setting of the same name outside the overrides.
  if (lookupHostSetting(theConfig, theValue, configvar))
    return fixPathSetting(*find_host_setting(theConfig, configvar), theValue);

  // Then try finding variable.configpath and then host specific
  // configuration files from there

  configvar = theVariable + ".configpath";

  std::string configpath;
  if (!lookupPathSetting(theConfig, configpath, configvar))
    return false;

  // Try searching the directory for host specific files

  if (!std::filesystem::is_directory(configpath))
    return false;

  // For name.host.domain try in this order:
  //   name.host.domain.conf
  //   name.host.conf
  //   name.conf

  std::string failed_filenames;

  std::string hostname = boost::asio::ip::host_name();
  while (!hostname.empty())
  {
    std::string tmp = configpath + "/" + hostname + ".conf";
    if (std::filesystem::exists(tmp))
    {
      theValue = tmp;
      return true;
    }

    if (!failed_filenames.empty())
      failed_filenames += ", ";
    failed_filenames += tmp;

    // Remove next .suffix from hostname

    auto lastpos = hostname.find_last_of('.');
    if (lastpos == std::string::npos)
      break;

    hostname.resize(lastpos);
  }

  // If configpath is used, there really should be a host specific
  // configuration file. Hence we do not just return false, but
  // throw instead in order to provide a good error message.

  throw Fmi::Exception(BCP, "Host specific configuration file not found")
      .addParameter("component", theVariable)
      .addParameter("configpath", configpath)
      .addParameter("hostname", boost::asio::ip::host_name())
      .addDetail("Tested filenames: " + failed_filenames);
}

// ----------------------------------------------------------------------
/*!
 * \brief Expand internal and environment variables in string settings
 */
// ----------------------------------------------------------------------

void expandVariables(libconfig::Config& theConfig, libconfig::Setting& theSetting)
{
  switch (theSetting.getType())
  {
    case libconfig::Setting::TypeString:
    {
      // Copypast from grid-files ConfigurationFile::parseValue
      std::string val = theSetting;
      // The full path is needed to recognize a reference to the setting itself: a nested
      // setting may refer to a top level setting of the same name
      std::string varname = theSetting.getPath();
      val = expand_string_variables(theConfig, varname, val);
      theSetting = val;  // Replace original value with expanded value

      break;
    }
    case libconfig::Setting::TypeGroup:
    case libconfig::Setting::TypeArray:
    case libconfig::Setting::TypeList:
    {
      for (auto i = 0; i < theSetting.getLength(); i++)
        expandVariables(theConfig, theSetting[i]);
      break;
    }
    default:
      break;
  }
}

void expandVariables(libconfig::Config& theConfig)
{
  expandVariables(theConfig, theConfig.getRoot());
}

// ----------------------------------------------------------------------
/*!
 * \brief Compute SHA256 hash of a libconfig::Setting tree
 *
 * Recursively hashes the path, type, and value of each setting,
 * producing a content-based digest that is independent of file
 * modification time and whitespace.  The result is base64 encoded.
 */
// ----------------------------------------------------------------------

std::string config_hash(const libconfig::Setting& setting)
{
  // The EVP interface: the SHA256_* functions are deprecated since OpenSSL 3.0
  std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(), &EVP_MD_CTX_free);
  if (!ctx || EVP_DigestInit_ex(ctx.get(), EVP_sha256(), nullptr) != 1)
    throw Fmi::Exception(BCP, "Failed to initialize SHA256 digest");
  sha256_update_setting(ctx.get(), setting);
  unsigned char digest[EVP_MAX_MD_SIZE];
  unsigned int len = 0;
  if (EVP_DigestFinal_ex(ctx.get(), digest, &len) != 1)
    throw Fmi::Exception(BCP, "Failed to finalize SHA256 digest");
  return Fmi::Base64::encode(std::string(reinterpret_cast<const char*>(digest), len));
}

// ----------------------------------------------------------------------
/*!
 * \brief Compute SHA256 hash of a libconfig::Config (its root setting)
 */
// ----------------------------------------------------------------------

std::string config_hash(const libconfig::Config& config)
{
  return config_hash(config.getRoot());
}

// ----------------------------------------------------------------------
/*!
 * \brief Parse a byte size setting
 *
 * The setting may be an integer, a long integer, or a string with an
 * optional unit such as "32G". See ConfigTools.h for the details.
 */
// ----------------------------------------------------------------------

std::size_t parseSize(const libconfig::Setting& theSetting)
{
  try
  {
    switch (theSetting.getType())
    {
      case libconfig::Setting::TypeInt:
      {
        const int value = theSetting;
        if (value < 0)
          throw Fmi::Exception(BCP, "A byte size setting cannot be negative");
        return static_cast<std::size_t>(value);
      }
      case libconfig::Setting::TypeInt64:
      {
        const long long value = theSetting;
        if (value < 0)
          throw Fmi::Exception(BCP, "A byte size setting cannot be negative");
        if (static_cast<unsigned long long>(value) > std::numeric_limits<std::size_t>::max())
          throw Fmi::Exception(BCP, "A byte size setting is too large to be represented");
        return static_cast<std::size_t>(value);
      }
      case libconfig::Setting::TypeString:
        return Fmi::stosz(theSetting.c_str());
      default:
        throw Fmi::Exception(BCP, "A byte size setting must be an integer or a string");
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to parse a byte size setting")
        .addParameter("variable", theSetting.getPath());
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Lookup a byte size setting
 */
// ----------------------------------------------------------------------

bool lookupSizeSetting(const libconfig::Config& theConfig,
                       std::size_t& theValue,
                       const std::string& theVariable)
{
  try
  {
    const auto* setting = find_host_setting(theConfig, theVariable);
    if (setting == nullptr)
      return false;

    theValue = parseSize(*setting);
    return true;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Error trying to find byte size setting value")
        .addParameter("variable", theVariable);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Lookup a byte size setting with a default value
 */
// ----------------------------------------------------------------------

std::size_t lookupSizeSetting(const libconfig::Config& theConfig,
                              const std::string& theVariable,
                              std::size_t theDefault)
{
  std::size_t value = theDefault;
  lookupSizeSetting(theConfig, value, theVariable);
  return value;
}

}  // namespace Spine
}  // namespace SmartMet
