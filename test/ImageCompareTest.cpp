// The image comparison of smartmet-plugin-test. The code is part of the
// application, not of the library, hence it is included here.
#include "../app/ImageCompare.cpp"
#include <boost/test/included/unit_test.hpp>
#include <cstring>
#include <unistd.h>

using namespace boost::unit_test;

namespace ic = SmartMet::Spine::ImageCompare;

namespace
{
const ic::Limits limits;

struct TemporaryDirectory
{
  TemporaryDirectory()
      : path(fs::temp_directory_path() / ("ImageCompareTest-" + std::to_string(getpid())))
  {
    fs::remove_all(path);
  }
  ~TemporaryDirectory()
  {
    std::error_code ec;
    fs::remove_all(path, ec);
  }
  fs::path path;
};

// A gradient, with a square of the given size painted black
Magick::Image make_image(unsigned width, unsigned height, unsigned square = 0)
{
  std::vector<unsigned char> pixels;
  for (unsigned y = 0; y < height; y++)
    for (unsigned x = 0; x < width; x++)
    {
      const bool black = (x < square && y < square);
      pixels.push_back(black ? 0 : 100 + x);
      pixels.push_back(black ? 0 : 100 + y);
      pixels.push_back(black ? 0 : 200);
    }
  return Magick::Image(width, height, "RGB", Magick::CharPixel, pixels.data());
}

std::string encode(Magick::Image image, const std::string& format)
{
  Magick::Blob blob;
  image.magick(format);
  image.write(&blob);
  return {static_cast<const char*>(blob.data()), blob.length()};
}

std::string encode(std::vector<Magick::Image> frames, const std::string& format)
{
  Magick::Blob blob;
  for (auto& frame : frames)
    frame.magick(format);
  Magick::writeImages(frames.begin(), frames.end(), &blob, true);
  return {static_cast<const char*>(blob.data()), blob.length()};
}

bool contains(const std::string& text, const std::string& part)
{
  return text.find(part) != std::string::npos;
}
}  // namespace

test_suite* init_unit_test_suite(int argc, char* argv[])
{
  const char* name = "Image comparison tester";
  unit_test_log.set_threshold_level(log_messages);
  framework::master_test_suite().p_name.value = name;
  BOOST_TEST_MESSAGE("");
  BOOST_TEST_MESSAGE(name);
  BOOST_TEST_MESSAGE(std::string(std::strlen(name), '='));
  Magick::InitializeMagick(nullptr);
  return NULL;
}

BOOST_AUTO_TEST_SUITE(image_compare_tests)

BOOST_AUTO_TEST_CASE(media_types)
{
  BOOST_TEST_MESSAGE("+ [ImageCompare] Media types");
  BOOST_CHECK(ic::is_raster_image("image/png"));
  BOOST_CHECK(ic::is_raster_image("Image/WebP"));
  BOOST_CHECK(!ic::is_raster_image("image/svg+xml"));
  BOOST_CHECK(!ic::is_raster_image("application/json"));
  BOOST_CHECK(!ic::is_raster_image(""));
}

BOOST_AUTO_TEST_CASE(equal_pixels)
{
  BOOST_TEST_MESSAGE("+ [ImageCompare] Equal pixels in different files");
  TemporaryDirectory dir;
  auto image = make_image(50, 40);
  const auto expected = encode(image, "PNG");
  image.comment("The metadata is not compared");
  const auto result = encode(image, "PNG");
  BOOST_REQUIRE(expected != result);

  const auto cmp = ic::compare(expected, result, limits, dir.path / "a.get");
  BOOST_CHECK_MESSAGE(cmp.status == ic::Status::Ok, cmp.message);
  BOOST_CHECK_EQUAL(cmp.message, "equal pixels");
  BOOST_CHECK(fs::is_empty(dir.path));
}

BOOST_AUTO_TEST_CASE(limits_and_files)
{
  BOOST_TEST_MESSAGE("+ [ImageCompare] PSNR limits and the files left for inspection");
  TemporaryDirectory dir;
  const auto expected = encode(make_image(50, 40), "PNG");
  const auto result = encode(make_image(50, 40, 10), "PNG");
  const auto base = dir.path / "sub" / "wms::a.get";
  const std::string prefix = (dir.path / "sub" / "wms__a.get_").string();

  // The PSNR of the images is about 18 dB
  for (const auto status : {ic::Status::Error, ic::Status::Warning})
  {
    ic::Limits lim;
    if (status == ic::Status::Warning)
      lim.error = 10;
    const auto cmp = ic::compare(expected, result, lim, base);
    BOOST_CHECK(cmp.status == status);
    BOOST_CHECK_EQUAL(contains(cmp.message, "is less than 30 dB"), status == ic::Status::Error);
    BOOST_CHECK_MESSAGE(contains(cmp.description, "1 changed spot, largest"), cmp.description);
    BOOST_CHECK_EQUAL(cmp.files.size(), 3U);
    for (const char* name :
         {"expected.png", "result.png", "difference.png", "overlay.png", "error.webp"})
      BOOST_CHECK_MESSAGE(fs::exists(prefix + name), name);
  }

  // The animation alternates between the two images
  std::vector<Magick::Image> frames;
  Magick::readImages(&frames, prefix + "error.webp");
  BOOST_CHECK_EQUAL(frames.size(), 2U);

  // The files of earlier runs are removed when the images are equal enough
  ic::Limits low;
  low.error = 5;
  low.warning = 10;
  const auto cmp = ic::compare(expected, result, low, base);
  BOOST_CHECK_MESSAGE(cmp.status == ic::Status::Ok, cmp.message);
  BOOST_CHECK(cmp.files.empty());
  BOOST_CHECK(fs::is_empty(dir.path / "sub"));

  ic::compare(expected, result, limits, base);
  BOOST_CHECK(!fs::is_empty(dir.path / "sub"));
  ic::remove_files(base);
  BOOST_CHECK(fs::is_empty(dir.path / "sub"));
}

// The brightness (0-1) of a pixel. Fails if the pixel is transparent.
double brightness(const fs::path& file, unsigned x, unsigned y)
{
  Magick::Image image(file.string());
  unsigned char rgba[4];
  image.write(x, y, 1, 1, "RGBA", Magick::CharPixel, rgba);
  BOOST_CHECK_EQUAL(int(rgba[3]), 255);
  return (rgba[0] + rgba[1] + rgba[2]) / (3 * 255.0);
}

BOOST_AUTO_TEST_CASE(difference_image)
{
  BOOST_TEST_MESSAGE("+ [ImageCompare] PSNR value and the difference image");
  TemporaryDirectory dir;

  for (const char* background : {"white", "transparent"})
  {
    // A quarter of the image is black instead of the background
    const Magick::Image expected(Magick::Geometry(40, 40), Magick::Color(background));
    Magick::Image result = expected;
    result.composite(Magick::Image(Magick::Geometry(20, 20), Magick::Color("black")),
                     0,
                     0,
                     Magick::OverCompositeOp);
    const auto cmp = ic::compare(
        encode(expected, "PNG"), encode(result, "PNG"), limits, dir.path / "a.get");
    BOOST_CHECK(cmp.status == ic::Status::Error);

    if (std::string(background) == "white")
    {
      // The mean squared error is 1/4
      BOOST_CHECK_MESSAGE(contains(cmp.message, "PSNR 6.02 dB"), cmp.message);
      const auto file = dir.path / "a.get_difference.png";
      BOOST_CHECK_GT(brightness(file, 5, 5), 0.9);
      BOOST_CHECK_LT(brightness(file, 30, 30), 0.1);
    }
    else
      brightness(dir.path / "a.get_difference.png", 5, 5);
  }
}

BOOST_AUTO_TEST_CASE(different_depths)
{
  BOOST_TEST_MESSAGE("+ [ImageCompare] Images of different depths");
  TemporaryDirectory dir;
  // ImageMagick writes a black and white PNG with 1 bit per pixel
  const Magick::Image white(Magick::Geometry(50, 40), Magick::Color("white"));
  const auto cmp = ic::compare(
      encode(white, "PNG"), encode(make_image(50, 40), "PNG"), limits, dir.path / "a.get");
  BOOST_CHECK(cmp.status == ic::Status::Error);
  BOOST_CHECK_MESSAGE(contains(cmp.message, "is less than"), cmp.message);
}

BOOST_AUTO_TEST_CASE(different_sizes)
{
  BOOST_TEST_MESSAGE("+ [ImageCompare] Images of different sizes");
  TemporaryDirectory dir;
  const auto cmp = ic::compare(encode(make_image(50, 40), "PNG"),
                               encode(make_image(50, 41), "PNG"),
                               limits,
                               dir.path / "a.get");
  BOOST_CHECK(cmp.status == ic::Status::Error);
  BOOST_CHECK_EQUAL(cmp.message, "image size is 50x41, expected 50x40");
  BOOST_CHECK_EQUAL(cmp.files.size(), 2U);
}

BOOST_AUTO_TEST_CASE(animation)
{
  BOOST_TEST_MESSAGE("+ [ImageCompare] A difference in the second frame of an animation");
  TemporaryDirectory dir;
  const auto first = make_image(50, 40);
  const auto expected = encode({first, make_image(50, 40, 10)}, "GIF");
  const auto result = encode({first, make_image(50, 40, 20)}, "GIF");
  auto cmp = ic::compare(expected, result, limits, dir.path / "a.get");
  BOOST_CHECK(cmp.status == ic::Status::Error);
  BOOST_CHECK_MESSAGE(contains(cmp.message, "is less than"), cmp.message);

  cmp = ic::compare(expected, expected, limits, dir.path / "a.get");
  BOOST_CHECK_MESSAGE(cmp.status == ic::Status::Ok, cmp.message);
}

BOOST_AUTO_TEST_CASE(invalid_images)
{
  BOOST_TEST_MESSAGE("+ [ImageCompare] Contents which are not images");
  TemporaryDirectory dir;
  const auto image = encode(make_image(50, 40), "PNG");
  for (const char* text : {"", "Not an image\n"})
  {
    auto cmp = ic::compare(image, text, limits, dir.path / "a.get");
    BOOST_CHECK(cmp.status == ic::Status::Error);
    BOOST_CHECK_MESSAGE(contains(cmp.message, "reading the result image failed"), cmp.message);

    cmp = ic::compare(text, image, limits, dir.path / "a.get");
    BOOST_CHECK(cmp.status == ic::Status::Error);
    BOOST_CHECK_MESSAGE(contains(cmp.message, "reading the expected image failed"), cmp.message);
  }
}

BOOST_AUTO_TEST_SUITE_END()
