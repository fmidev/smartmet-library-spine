// ======================================================================
/*!
 * \brief Comparison of image responses in smartmet-plugin-test
 *
 * The images are compared by their peak signal-to-noise ratio (PSNR), see
 * Fmi::imageDifferencePSNR in smartmet-library-regression. The larger the
 * PSNR the smaller the difference, and it is infinite for equal pixels.
 *
 * The PSNR is an average, so a missing symbol in a large image hardly changes it.
 * Hence the differences are also located with Fmi::structuralImageDiff, which
 * ignores anti-aliasing and displacements of 1-2 pixels. This is for the report only,
 * the status depends on the PSNR alone.
 *
 * All frames of animated images are compared, but not their timing. Metadata
 * and color profiles are ignored.
 */
// ======================================================================

#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace SmartMet
{
namespace Spine
{
namespace ImageCompare
{
// Limits of the PSNR (dB)
struct Limits
{
  double error = 30;    // smaller values are errors
  double warning = 50;  // smaller values are warnings
};

enum class Status
{
  Ok,
  Warning,  // accepted, but the difference is worth checking
  Error
};

struct Result
{
  Status status = Status::Error;
  std::string message;                       // the PSNR, or why the comparison failed
  std::string description;                   // what differs, may be empty
  std::vector<std::filesystem::path> files;  // the files to look at
};

// Is the media type (without parameters) a raster image which can be compared?
// SVG images are not, they are compared as text.
bool is_raster_image(const std::string& media_type);

// Compare the contents of two image files. Unless the status is Ok, these files are left
// for inspection, as far as they could be created:
//
//   <base>_expected.png, <base>_result.png   the images
//   <base>_difference.png                    difference of the pixels, contrast enhanced
//   <base>_overlay.png                       the changes marked on the faded expected image
//   <base>_error.webp                        animation alternating between the images
//
// Colons in the file name of the base are replaced by underscores,
// since ImageMagick would take the text before a colon as an image format.
Result compare(const std::string& expected,
               const std::string& result,
               const Limits& limits,
               const std::filesystem::path& base);

// Remove the files left by an earlier comparison
void remove_files(const std::filesystem::path& base);

}  // namespace ImageCompare
}  // namespace Spine
}  // namespace SmartMet
