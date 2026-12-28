#include "ImageCompare.h"
#include <Magick++.h>
#include <boost/algorithm/string.hpp>
#include <fmt/format.h>
#include <smartmet/regression/ImageTools.h>
#include <smartmet/regression/StructuralImageDiff.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

namespace SmartMet
{
namespace Spine
{
namespace ImageCompare
{
namespace
{
void initialize_magick()
{
  static const bool initialized = []()
  {
    Magick::InitializeMagick(nullptr);
    return true;
  }();
  (void)initialized;
}

// Read an image. The frames of an animation are stacked vertically into one image,
// since imageDifferencePSNR would compare only the first ones.
Magick::Image read_image(const std::string& data)
{
  std::vector<Magick::Image> frames;
  try
  {
    Magick::readImages(&frames, Magick::Blob(data.data(), data.size()));
  }
  catch (const Magick::Warning&)
  {
    // For example an unusual color profile. The image has been read.
  }

  if (frames.empty())
    throw std::runtime_error("no image data");

  Magick::Image image = frames.front();
  if (frames.size() > 1)
  {
    // The frames may cover only the changed part of the image
    std::vector<Magick::Image> full_frames;
    Magick::coalesceImages(&full_frames, frames.begin(), frames.end());
    Magick::appendImages(&image, full_frames.begin(), full_frames.end(), true);
  }
  image.strip();
  return image;
}

bool has_transparency(Magick::Image image)
{
  std::vector<unsigned char> alpha(image.columns() * image.rows());
  image.write(0, 0, image.columns(), image.rows(), "A", Magick::CharPixel, alpha.data());
  return std::any_of(alpha.begin(), alpha.end(), [](unsigned char value) { return value != 255; });
}

// Always 8 bits per channel, since imageDifferencePSNR requires equal depths and the
// depth of an ordinary PNG depends on the colors of the image. An alpha channel is
// written only if needed, since it increases the PSNR of opaque images.
void write_png(Magick::Image image, const fs::path& filename, bool alpha)
{
  image.write((alpha ? "PNG32:" : "PNG24:") + filename.string());
}

// The alpha channel of a difference is not useful, it may hide the whole image
void make_opaque(const fs::path& filename)
{
  Magick::Image image(filename.string());
  image.alphaChannel(Magick::OpaqueAlphaChannel);
  image.write("PNG24:" + filename.string());
}

std::string size_string(const Magick::Image& image)
{
  return fmt::format("{}x{}", image.columns(), image.rows());
}

// The files left for inspection, see compare
struct Files
{
  explicit Files(const fs::path& base)
  {
    std::string name = base.filename().string();
    std::replace(name.begin(), name.end(), ':', '_');
    const auto file = [&](const char* suffix) { return base.parent_path() / (name + suffix); };
    expected = file("_expected.png");
    result = file("_result.png");
    difference = file("_difference.png");
    overlay = file("_overlay.png");
    animation = file("_error.webp");
  }

  void remove() const
  {
    std::error_code ec;
    for (const auto& file : {expected, result, difference, overlay, animation})
      fs::remove(file, ec);
  }

  fs::path expected;
  fs::path result;
  fs::path difference;
  fs::path overlay;
  fs::path animation;
};

// An animation alternating between the images makes the changes easy to see
void write_animation(const Magick::Image& expected,
                     const Magick::Image& result,
                     const fs::path& filename)
{
  const std::size_t max_size = 16383;  // the limit of WebP
  std::vector<Magick::Image> frames{expected, result};
  for (auto& frame : frames)
  {
    if (frame.columns() > max_size || frame.rows() > max_size)
      frame.crop(Magick::Geometry(std::min<std::size_t>(frame.columns(), max_size),
                                  std::min<std::size_t>(frame.rows(), max_size)));
    frame.magick("WEBP");
    frame.quality(95);
    frame.animationDelay(50);  // 1/100 seconds
    frame.animationIterations(0);
    frame.gifDisposeMethod(Magick::BackgroundDispose);
  }
  Magick::writeImages(frames.begin(), frames.end(), "WEBP:" + filename.string(), true);
}

// What differs according to the structural comparison
std::string describe(const Fmi::StructuralDiffResult& diff)
{
  std::string text;
  if (diff.clusterCount > 0)
    text = fmt::format("{} changed spot{}, largest {} px at {}x{}+{}+{}",
                       diff.clusterCount,
                       diff.clusterCount == 1 ? "" : "s",
                       diff.largestClusterArea,
                       diff.boxW,
                       diff.boxH,
                       diff.boxX,
                       diff.boxY);
  if (diff.areaChange)
    text += fmt::format("{}changed area of {} px at {}x{}+{}+{}",
                        text.empty() ? "" : ", ",
                        diff.largestArea,
                        diff.areaW,
                        diff.areaH,
                        diff.areaX,
                        diff.areaY);
  return text.empty() ? "only minor differences, no distinct changed spots" : text;
}

// Locate the differences and create the files for the report. Failures here do not
// affect the status.
void report_differences(const Magick::Image& expected_image,
                        const Magick::Image& result_image,
                        const Files& files,
                        Result& result)
{
  try
  {
    result.description =
        describe(Fmi::structuralImageDiff(files.result, files.expected, files.overlay));
  }
  catch (const std::exception& e)
  {
    result.description = std::string("locating the differences failed: ") + e.what();
  }

  try
  {
    write_animation(expected_image, result_image, files.animation);
  }
  catch (const std::exception& e)
  {
    result.description += std::string(", creating the animation failed: ") + e.what();
  }

  std::error_code ec;
  for (const auto& file : {files.overlay, files.animation, files.difference})
    if (fs::exists(file, ec))
      result.files.push_back(file);
}

}  // namespace

void remove_files(const fs::path& base)
{
  Files(base).remove();
}

bool is_raster_image(const std::string& media_type)
{
  return boost::algorithm::istarts_with(media_type, "image/") &&
         !boost::algorithm::istarts_with(media_type, "image/svg");
}

Result compare(const std::string& expected,
               const std::string& result,
               const Limits& limits,
               const fs::path& base)
{
  const Files files(base);
  files.remove();  // from an earlier run

  Result ret;
  std::string stage = "reading the result image failed";
  try
  {
    initialize_magick();
    if (!base.parent_path().empty())
      fs::create_directories(base.parent_path());

    const auto result_image = read_image(result);
    stage = "reading the expected image failed";
    const auto expected_image = read_image(expected);

    stage = "image comparison failed";
    const bool alpha = has_transparency(result_image) || has_transparency(expected_image);
    write_png(result_image, files.result, alpha);
    write_png(expected_image, files.expected, alpha);

    if (result_image.size() != expected_image.size())
    {
      ret.message = fmt::format("image size is {}, expected {}",
                                size_string(result_image),
                                size_string(expected_image));
      ret.files = {files.result, files.expected};
      return ret;
    }

    const double psnr = Fmi::imageDifferencePSNR(files.result, files.expected, files.difference);
    if (alpha)
      make_opaque(files.difference);

    // Written so that a NaN is an error
    if (psnr >= limits.error)
      ret.status = (psnr >= limits.warning ? Status::Ok : Status::Warning);

    ret.message = (std::isinf(psnr) ? "equal pixels" : fmt::format("PSNR {:.2f} dB", psnr));
    if (ret.status == Status::Error)
      ret.message += fmt::format(" is less than {} dB", limits.error);

    if (ret.status == Status::Ok)
      files.remove();
    else
      report_differences(expected_image, result_image, files, ret);
  }
  catch (const std::exception& e)
  {
    ret.status = Status::Error;
    ret.message = stage + ": " + e.what();
  }
  return ret;
}

}  // namespace ImageCompare
}  // namespace Spine
}  // namespace SmartMet
