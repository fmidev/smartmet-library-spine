#include "HTTP.h"
#include <regression/tframe.h>
#include <cstddef>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace HTTPTest
{
void noheaders()
{
  std::string request = "GET /test/server?param1=hei&param20=moi HTTP/1.0\r\n\r\n";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    if (req.second->toString() == request)
    {
      TEST_PASSED();
    }
    else
    {
      TEST_FAILED("Incorrect results on request: \n\"" + request + "\"\n\"" +
                  req.second->toString() + "\"");
    }
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void spaces()
{
  std::string request = "GET /test/server?param1=hei+moi+space HTTP/1.0\r\n\r\n";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    if (req.second->toString() == "GET /test/server?param1=hei%20moi%20space HTTP/1.0\r\n\r\n")
    {
      TEST_PASSED();
    }
    else
    {
      TEST_FAILED("Incorrect results on request: \n\"" + request + "\"\n\"" +
                  req.second->toString() + "\"");
    }
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void flagparam()
{
  std::string request = "GET /test/server?param1&param2=hei+moi&param3 HTTP/1.0\r\n\r\n";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    auto param1 = req.second->getParameter("param1");
    auto param3 = req.second->getParameter("param3");
    if (!param1)
    {
      TEST_FAILED("Parameter param1 not found");
    }
    if (!param3)
    {
      TEST_FAILED("Parameter param3 not found");
    }
    if (*param1 == "" && *param3 == "")
    {
      TEST_PASSED();
    }
    else
    {
      TEST_FAILED("Incorrect results on request: \n\"" + request + "\"\n\"" +
                  req.second->toString() + "\"");
    }
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void emptyparampair()
{
  std::string request = "GET /test/server?&param1=hei&&param2=moi HTTP/1.0\r\n\r\n";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    if (req.second->toString() == "GET /test/server?param1=hei&param2=moi HTTP/1.0\r\n\r\n")
    {
      auto par1 = req.second->getParameter("param1");
      if (*par1 == "hei")
      {
        TEST_PASSED();
      }
      else
      {
        TEST_FAILED("Incorrect param1 value: " + *par1);
      }
    }
    else
    {
      TEST_FAILED("Incorrect results on request: \n\"" + request + "\"\n\"" +
                  req.second->toString() + "\"");
    }
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }

  request = "GET /test/server?param1=hei&param2=moi&& HTTP/1.0\r\n\r\n";

  req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    if (req.second->toString() == "GET /test/server?param1=hei&param2=moi HTTP/1.0\r\n\r\n")
    {
      TEST_PASSED();
    }
    else
    {
      TEST_FAILED("Incorrect results on request: \n\"" + request + "\"\n\"" +
                  req.second->toString() + "\"");
    }
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }

  request = "GET /test/server?param1=hei&&&&param2=moi&& HTTP/1.0\r\n\r\n";

  req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    if (req.second->toString() == "GET /test/server?param1=hei&param2=moi HTTP/1.0\r\n\r\n")
    {
      TEST_PASSED();
    }
    else
    {
      TEST_FAILED("Incorrect results on request: \n\"" + request + "\"\n\"" +
                  req.second->toString() + "\"");
    }
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void emptyparam()
{
  std::string request = "GET /test/server?param1=&param2=2 HTTP/1.0\r\n\r\n";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    if (req.second->toString() == "GET /test/server?param1=&param2=2 HTTP/1.0\r\n\r\n")
    {
      TEST_PASSED();
    }
    else
    {
      TEST_FAILED("Incorrect results on request: \n\"" + request + "\"\n\"" +
                  req.second->toString() + "\"");
    }
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void emptylastparam()
{
  std::string request = "GET /test/server?param1= HTTP/1.0\r\n\r\n";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    if (req.second->toString() == "GET /test/server?param1= HTTP/1.0\r\n\r\n")
    {
      TEST_PASSED();
    }
    else
    {
      TEST_FAILED("Incorrect results on request: \n\"" + request + "\"\n\"" +
                  req.second->toString() + "\"");
    }
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void testplus()
{
  std::string request = "GET /test/server?param1=moi+%2B+moi HTTP/1.0\r\n\r\n";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    auto res = req.second->getParameter("param1");
    if (*res == "moi + moi")
    {
      TEST_PASSED();
    }
    else
    {
      TEST_FAILED("Incorrect results on request: \n\"" + request + "\"\n\"" + *res + "\"");
    }
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void obfuscated_header()
{
  // Here header-like entity is actually part of the body
  std::string request = "GET /test/server?param1=hei+moi+space HTTP/1.0\r\n\r\n";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    if (req.second->toString() == "GET /test/server?param1=hei%20moi%20space HTTP/1.0\r\n\r\n")
    {
      TEST_PASSED();
    }
    else
    {
      TEST_FAILED("Incorrect results on request: \n\"" + request + "\"\n\"" +
                  req.second->toString() + "\"");
    }
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void qquery()
{
  std::string request =
      "GET "
      "/test/"
      "server?paramId=1&validTime=20130307120000&producerId=230&dataType=2&projection="
      "stereographic,20.0,90.0,60.0:-5.7643213,48.5511121,67.0738805,64.7340172&gridSize=40,40&"
      "maxDecimals=1&requestType=grid&format=png&contour=0%200%20966%20553&c1=1%205.0%200.0%20900."
      "0%201050.0%20rgba(40,40,40,160)%20none%201.0%20%202.0%203%2016%20def%20none%20none%201 "
      "HTTP/1.0\r\n\r\n";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    auto param = req.second->getParameter("c1");
    if (!param)
    {
      TEST_FAILED("Parameter \"c1\" not found.");
    }
    if (*param != "1 5.0 0.0 900.0 1050.0 rgba(40,40,40,160) none 1.0  2.0 3 16 def none none 1")
    {
      TEST_FAILED("Incorrect results on parameter Name: \"" + *param + "\"");
    }

    TEST_PASSED();
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void qquerylua()
{
  std::string request =
      "GET "
      "/test/"
      "server?code=local+locs%3D{latlon%2860.89%2C26.94%29}+local+r%2Cerr%3D+HIR{hybrid%3Dtrue}"
      "assert%28r%2Cerr%29+return+cross%28+r%2C+P%2C+locs%2C+validtime%29%2Ccross%28+r%2C+%22%3A3%"
      "22%2C+locs%2C+validtime+%29&validtime=20130305090000&decimals=1 HTTP/1.0\r\n\r\n";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    std::string result = req.second->toString();

    auto parsedBack = SmartMet::Spine::HTTP::parseRequest(result);

    auto param = parsedBack.second->getParameter("code");
    if (!param)
    {
      TEST_FAILED("Parameter \"code\" not found.");
    }
    if (*param !=
        "local locs={latlon(60.89,26.94)} local r,err= HIR{hybrid=true}assert(r,err) return cross( "
        "r, P, locs, validtime),cross( r, \":3\", locs, validtime )")
    {
      TEST_FAILED("Incorrect results on parameter Name: \"" + *param + "\"");
    }

    TEST_PASSED();
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void encodequery()
{
  std::string request =
      "GET "
      "/test/"
      "server?code=local%20locs%3D%7Blatlon%2860.89%2C26.94%29%7D%20local%20r%2Cerr%3D%20HIR%"
      "7Bhybrid%3Dtrue%7Dassert%28r%2Cerr%29%20return%20cross%28%20r%2C%20P%2C%20locs%2C%"
      "20validtime%29%2Ccross%28%20r%2C%20%22%3A3%22%2C%20locs%2C%20validtime%20%29 "
      "HTTP/1.0\r\n\r\n";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    if (req.second->toString() == request)
    {
      TEST_PASSED();
    }
    else
    {
      TEST_FAILED("Incorrect results on request: \n\"" + request + "\"\n\"" +
                  req.second->toString() + "\"");
    }
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void multipleget()
{
  std::string request = "GET /test/server?param1=hei&param1=moi HTTP/1.0\r\n\r\n";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    if (req.second->toString() == request)
    {
      TEST_PASSED();
    }
    else
    {
      TEST_FAILED("Incorrect results on request: \n\"" + request + "\"\n\"" +
                  req.second->toString() + "\"");
    }
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void withheaders()
{
  std::string request =
      "GET /test/server?param1=hei&param20=moi HTTP/1.0\r\nFrom: tuomo.lauri@fmi.fi\r\nUser-Agent: "
      "FakeBrowser\r\n\r\n";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    if (req.second->toString() == request)
    {
      TEST_PASSED();
    }
    else
    {
      TEST_FAILED("Incorrect results on request: \n\"" + request + "\"\n\"" +
                  req.second->toString() + "\"");
    }
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void headersandcontent()
{
  std::string request =
      "POST /test/server HTTP/1.0\r\nContent-Length: 11\r\nContent-Type: text/ascii\r\nFrom: "
      "tuomo.lauri@fmi.fi\r\nUser-Agent: FakeBrowser\r\n\r\nBodyContent";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    if (req.second->toString() == request)
    {
      TEST_PASSED();
    }
    else
    {
      TEST_FAILED("Incorrect results on request: \n\"" + request + "\"\n\"" +
                  req.second->toString() + "\"");
    }
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void post()
{
  std::string request =
      "POST /test/server HTTP/1.0\r\nContent-Length: 11\r\nContent-Type: text/ascii\r\nFrom: "
      "tuomo.lauri@fmi.fi\r\nUser-Agent: FakeBrowser\r\n\r\nBodyContent";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    if (req.second->toString() == request)
    {
      TEST_PASSED();
    }
    else
    {
      TEST_FAILED("Incorrect results on request: \n\"" + request + "\"\n\"" +
                  req.second->toString() + "\"");
    }
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void postwitharguments()
{
  std::string request =
      "POST /test/server?foo1=bar&foor2=baz HTTP/1.0\r\nContent-Length: 11\r\nContent-Type: "
      "text/ascii\r\nFrom: tuomo.lauri@fmi.fi\r\nUser-Agent: FakeBrowser\r\n\r\nBodyContent";

  // The parameters of the URL stay in the URL, the body is not a form
  const std::string& correct = request;

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    if (req.second->toString() == correct)
    {
      TEST_PASSED();
    }
    else
    {
      TEST_FAILED("Incorrect results on request: \n\"" + request + "\"\n\"" +
                  req.second->toString() + "\"");
    }
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void urlencoded()
{
  std::string request =
      "POST /test/server HTTP/1.0\r\nContent-Length: 52\r\nContent-Type: "
      "application/x-www-form-urlencoded\r\nFrom: tuomo.lauri@fmi.fi\r\nUser-Agent: "
      "FakeBrowser\r\n\r\nName=John+Doe&Age=28&Formula=a+%2B+b+%3D%3D+13%25%21";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    auto param = req.second->getParameter("Name");
    if (!param)
    {
      TEST_FAILED("POST parameter \"Name\" not found.");
    }
    if (*param != "John Doe")
    {
      TEST_FAILED("Incorrect results on parameter Name: \"" + *param + "\"");
    }

    param = req.second->getParameter("Age");
    if (!param)
    {
      TEST_FAILED("POST parameter \"Age\" not found.");
    }
    if (*param != "28")
    {
      TEST_FAILED("Incorrect results on parameter Age: \"" + *param + "\"");
    }

    param = req.second->getParameter("Formula");
    if (!param)
    {
      TEST_FAILED("POST parameter \"Formula\" not found.");
    }
    if (*param != "a + b == 13%!")
    {
      TEST_FAILED("Incorrect results on parameter Formula: \"" + *param + "\"");
    }

    // Encoded line breaks are passed on as is
    auto req2 = SmartMet::Spine::HTTP::parseRequest(
        "POST /test/server HTTP/1.0\r\nContent-Length: 13\r\nContent-Type: "
        "application/x-www-form-urlencoded\r\n\r\nText=a%0D%0Ab");
    if (req2.first != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
      TEST_FAILED("Parse failed on request with Text=a%0D%0Ab");
    param = req2.second->getParameter("Text");
    if (!param || *param != "a\r\nb")
      TEST_FAILED("Incorrect results on parameter Text");

    TEST_PASSED();
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void postandget()
{
  std::string request =
      "POST /test/server?param1=foo%20bar HTTP/1.0\r\nContent-Length: 52\r\nContent-Type: "
      "application/x-www-form-urlencoded\r\nFrom: tuomo.lauri@fmi.fi\r\nUser-Agent: "
      "FakeBrowser\r\n\r\nName=John+Doe&Age=28&Formula=a+%2B+b+%3D%3D+13%25%21";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    auto param = req.second->getParameter("Name");
    if (!param)
    {
      TEST_FAILED("POST parameter \"Name\" not found.");
    }
    if (*param != "John Doe")
    {
      TEST_FAILED("Incorrect results on parameter Name: \"" + *param + "\"");
    }

    param = req.second->getParameter("Age");
    if (!param)
    {
      TEST_FAILED("POST parameter \"Age\" not found.");
    }
    if (*param != "28")
    {
      TEST_FAILED("Incorrect results on parameter Age: \"" + *param + "\"");
    }

    param = req.second->getParameter("Formula");
    if (!param)
    {
      TEST_FAILED("POST parameter \"Formula\" not found.");
    }
    if (*param != "a + b == 13%!")
    {
      TEST_FAILED("Incorrect results on parameter Formula: \"" + *param + "\"");
    }

    param = req.second->getParameter("param1");
    if (!param)
    {
      TEST_FAILED("GET parameter \"param1\" not found.");
    }
    if (*param != "foo bar")
    {
      TEST_FAILED("Incorrect results on parameter param1: \"" + *param + "\"");
    }

    TEST_PASSED();
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void caseinsensitiveurlencoded()
{
  std::string request =
      "POST /test/server HTTP/1.0\r\nContent-Length: 52\r\nContent-Type: "
      "application/x-www-form-urlencoded\r\nFrom: tuomo.lauri@fmi.fi\r\nUser-Agent: "
      "FakeBrowser\r\n\r\nNAMe=John+Doe&AGE=28&ForMUlA=a+%2B+b+%3D%3D+13%25%21";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    auto param = req.second->getParameter("Name");
    if (!param)
    {
      TEST_FAILED("POST parameter \"Name\" not found.");
    }
    if (*param != "John Doe")
    {
      TEST_FAILED("Incorrect results on parameter Name: \"" + *param + "\"");
    }

    param = req.second->getParameter("Age");
    if (!param)
    {
      TEST_FAILED("POST parameter \"Age\" not found.");
    }
    if (*param != "28")
    {
      TEST_FAILED("Incorrect results on parameter Age: \"" + *param + "\"");
    }

    param = req.second->getParameter("Formula");
    if (!param)
    {
      TEST_FAILED("POST parameter \"Formula\" not found.");
    }
    if (*param != "a + b == 13%!")
    {
      TEST_FAILED("Incorrect results on parameter Formula: \"" + *param + "\"");
    }

    TEST_PASSED();
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void caseinsensitiveheaders()
{
  std::string request =
      "GET /test/server?param1=hei&param20=moi HTTP/1.0\r\nConTent-LeNGth: 11\r\nContent-TYPE: "
      "text/ascii\r\nFrom: tuomo.lauri@fmi.fi\r\nUser-Agent: FakeBrowser\r\n\r\nBodyContent";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    auto param = req.second->getHeader("content-length");
    if (!param)
    {
      TEST_FAILED("Header \"Content-length\" not found.");
    }

    param = req.second->getHeader("content-type");
    if (!param)
    {
      TEST_FAILED("Header \"content-type\" not found.");
    }

    TEST_PASSED();
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void complexurlencoded()
{
  std::string request =
      "POST /test/server HTTP/1.0\r\nContent-Length: 63\r\nContent-Type: "
      "application/x-www-form-urlencoded\r\nFrom: tuomo.lauri@fmi.fi\r\nUser-Agent: "
      "FakeBrowser\r\n\r\nName=John+Doe&Age=28(%a%20%b)&Formula=a+%2B+b+%3D%3D+13%25%21%G";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    auto param = req.second->getParameter("Name");
    if (!param)
    {
      TEST_FAILED("POST parameter \"Name\" not found.");
    }
    if (*param != "John Doe")
    {
      TEST_FAILED("Incorrect results on parameter Name: \"" + *param + "\"");
    }

    param = req.second->getParameter("Age");
    if (!param)
    {
      TEST_FAILED("POST parameter \"Age\" not found.");
    }
    if (*param != "28(%a %b)")
    {
      TEST_FAILED("Incorrect results on parameter Age: \"" + *param + "\"");
    }

    param = req.second->getParameter("Formula");
    if (!param)
    {
      TEST_FAILED("POST parameter \"Formula\" not found.");
    }
    if (*param != "a + b == 13%!%G")
    {
      TEST_FAILED("Incorrect results on parameter Formula: \"" + *param + "\"");
    }

    TEST_PASSED();
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void emptyrequest()
{
  std::string request = "GET /serveri HTTP/1.0\r\n\r\n";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    std::string res = req.second->getResource();
    if (res == "/serveri")
    {
      TEST_PASSED();
    }
    else
    {
      TEST_FAILED("Wrong resource in parsed request: " + res);
    }
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void responseparse()
{
  std::string raw_response =
      "HTTP/1.0 503 Service Unavailable\r\nContent-Length: 9\r\n\r\nMoikkamoi";

  auto req = SmartMet::Spine::HTTP::parseResponse(raw_response);

  if (std::get<0>(req) == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    auto& response = std::get<1>(req);

    auto param = response->getHeader("Content-Length");
    if (!param)
    {
      TEST_FAILED("Header \"Content-Length\" not found.");
    }
    if (*param != "9")
    {
      TEST_FAILED("Incorrect results on parameter Name: \"" + *param + "\"");
    }

    std::string content = std::string(std::get<2>(req), raw_response.cend());

    if (content != "Moikkamoi")
    {
      TEST_FAILED("Incorrect response content");
    }

    if (response->getReasonPhrase() != "Service Unavailable")
    {
      TEST_FAILED("Incorrect response reason phrase");
    }

    TEST_PASSED();
  }
  else
  {
    TEST_FAILED("Parse failed on response: " + raw_response);
  }
}

void custom_status_serialization()
{
  SmartMet::Spine::HTTP::Response response;
  response.setStatus(SmartMet::Spine::HTTP::Status::high_load);

  const std::string headers = response.headersToString();

  if (headers.find("HTTP/1.0 503 High Load in Backend Server\r\n") == std::string::npos)
  {
    TEST_FAILED("Status line does not use 503 for high_load");
  }

  if (headers.find("X-SmartMet-Error: 1234\r\n") == std::string::npos)
  {
    TEST_FAILED("Missing X-SmartMet-Error header for high_load");
  }

  TEST_PASSED();
}

void custom_status_recovery_parse_response()
{
  std::string raw_response =
      "HTTP/1.0 503 High Load in Backend Server\r\nX-SmartMet-Error: "
      "1234\r\nContent-Length: 0\r\n\r\n";

  auto req = SmartMet::Spine::HTTP::parseResponse(raw_response);

  if (std::get<0>(req) != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    TEST_FAILED("Parse failed on response: " + raw_response);
  }

  auto& response = std::get<1>(req);

  if (response->getStatus() != SmartMet::Spine::HTTP::Status::high_load)
  {
    TEST_FAILED("Custom high_load status was not recovered from 503 response");
  }

  if (response->getReasonPhrase() != "High Load in Backend Server")
  {
    TEST_FAILED("Incorrect response reason phrase for recovered high_load status");
  }

  TEST_PASSED();
}

void custom_status_recovery_parse_response_full()
{
  std::string raw_response =
      "HTTP/1.0 503 Shutdown in progress\r\nX-SmartMet-Error: "
      "3210\r\nContent-Length: 4\r\n\r\nBusy";

  auto result = SmartMet::Spine::HTTP::parseResponseFull(raw_response);

  if (result.first != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    TEST_FAILED("Parse failed on response: " + raw_response);
  }

  auto& response = result.second;

  if (response->getStatus() != SmartMet::Spine::HTTP::Status::shutdown)
  {
    TEST_FAILED("Custom shutdown status was not recovered from 503 response");
  }

  if (response->getContent() != "Busy")
  {
    TEST_FAILED("Incorrect response content in parseResponseFull");
  }

  TEST_PASSED();
}

void custom_status_no_header_stays_service_unavailable()
{
  std::string raw_response =
      "HTTP/1.0 503 Service Unavailable\r\nContent-Length: 0\r\n\r\n";

  auto req = SmartMet::Spine::HTTP::parseResponse(raw_response);

  if (std::get<0>(req) != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    TEST_FAILED("Parse failed on response: " + raw_response);
  }

  auto& response = std::get<1>(req);

  if (response->getStatus() != SmartMet::Spine::HTTP::Status::service_unavailable)
  {
    TEST_FAILED("503 without X-SmartMet-Error must stay service_unavailable");
  }

  if (response->getReasonPhrase() != "Service Unavailable")
  {
    TEST_FAILED("Reason phrase changed unexpectedly for plain 503 response");
  }

  TEST_PASSED();
}

void custom_status_unknown_header_value_ignored_with_warning()
{
  std::string raw_response =
      "HTTP/1.0 503 Service Unavailable\r\nX-SmartMet-Error: 9999\r\nContent-Length: 0\r\n\r\n";

  std::ostringstream capturedErr;
  std::streambuf* originalErrBuf = std::cerr.rdbuf(capturedErr.rdbuf());

  auto req = SmartMet::Spine::HTTP::parseResponse(raw_response);

  std::cerr.rdbuf(originalErrBuf);

  if (std::get<0>(req) != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    TEST_FAILED("Parse failed on response: " + raw_response);
  }

  auto& response = std::get<1>(req);

  if (response->getStatus() != SmartMet::Spine::HTTP::Status::service_unavailable)
  {
    TEST_FAILED("Unknown X-SmartMet-Error value must keep status as service_unavailable");
  }

  const std::string warning = capturedErr.str();
  if (warning.find("Warning: Ignoring unknown X-SmartMet-Error value '9999'") ==
      std::string::npos)
  {
    TEST_FAILED("Expected warning for unknown X-SmartMet-Error value not found");
  }

  TEST_PASSED();
}

void hexresponseparse()
{
  std::string raw_response =
      "\x48\x54\x54\x50\x2f\x31\x2e\x30\x20\x32\x30\x30\x20\x4f\x4b\x0d\x0a\x43\x61\x63\x68\x65\x2d"
      "\x43\x6f\x6e\x74\x72\x6f\x6c\x3a\x20\x70\x75\x62\x6c\x69\x63\x2c\x20\x6d\x61\x78\x2d\x61\x67"
      "\x65\x3d\x36\x30\x0d\x0a\x43\x6f\x6e\x74\x65\x6e\x74\x2d\x4c\x65\x6e\x67\x74\x68\x3a\x20\x31"
      "\x33\x37\x32\x33\x37\x0d\x0a\x43\x6f\x6e\x74\x65\x6e\x74\x2d\x54\x79\x70\x65\x3a\x20\x69\x6d"
      "\x61\x67\x65\x2f\x70\x6e\x67\x0d\x0a\x44\x61\x74\x65\x3a\x20\x54\x75\x65\x2c\x20\x32\x34\x20"
      "\x4d\x61\x72\x20\x32\x30\x31\x35\x20\x31\x31\x3a\x32\x30\x3a\x31\x30\x20\x47\x4d\x54\x0d\x0a"
      "\x45\x78\x70\x69\x72\x65\x73\x3a\x20\x54\x75\x65\x2c\x20\x32\x34\x20\x4d\x61\x72\x20\x32\x30"
      "\x31\x35\x20\x31\x31\x3a\x32\x31\x3a\x31\x30\x20\x47\x4d\x54\x0d\x0a\x4c\x61\x73\x74\x2d\x4d"
      "\x6f\x64\x69\x66\x69\x65\x64\x3a\x20\x54\x75\x65\x2c\x20\x32\x34\x20\x4d\x61\x72\x20\x32\x30"
      "\x31\x35\x20\x31\x31\x3a\x32\x30\x3a\x31\x30\x20\x47\x4d\x54\x0d\x0a\x53\x65\x72\x76\x65\x72"
      "\x3a\x20\x42\x72\x61\x69\x6e\x53\x74\x6f\x72\x6d\x20\x53\x79\x6e\x61\x70\x73\x65\x20\x28\x30"
      "\x38\x3a\x31\x31\x3a\x31\x39\x20\x4d\x61\x72\x20\x31\x30\x20\x32\x30\x31\x35\x29\x0d\x0a\x56"
      "\x61\x72\x79\x3a\x20\x41\x63\x63\x65\x70\x74\x2d\x45\x6e\x63\x6f\x64\x69\x6e\x67\x0d\x0a\x0d"
      "\x0a\x89\x50\x4e\x47\x0d\x0a\x1a\x0a\x00\x00\x00\x0d\x49\x48\x44\x52\x00\x00\x02\x58\x00\x00"
      "\x02\x58\x08\x02\x00\x00\x00\x31\x04\x0f\x8b\x00\x00\x00\x06\x62\x4b\x47\x44\x00\xff\x00\xff"
      "\x00\xff\xa0";

  auto req = SmartMet::Spine::HTTP::parseResponse(raw_response);

  if (std::get<0>(req) == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    auto& response = std::get<1>(req);

    auto param = response->getHeader("Content-Length");
    if (!param)
    {
      TEST_FAILED("Header \"Content-Length\" not found.");
    }
    if (*param != "137237")
    {
      TEST_FAILED("Incorrect results on parameter Name: \"" + *param + "\"");
    }

    if (response->getReasonPhrase() != "OK")
    {
      TEST_FAILED("Incorrect response reason phrase");
    }

    TEST_PASSED();
  }
  else
  {
    TEST_FAILED("Parse failed on response: " + raw_response);
  }
}

void extendedresponseparse()
{
  std::string raw_response =
      "HTTP/1.0 200 OK\r\nCache-Control: public, max-age=60\r\nContent-Encoding: "
      "gzip\r\nContent-Length: 999\r\nContent-Type: image/png\r\nDate: Fri, 20 Mar 2015 08:42:28 "
      "GMT\r\nETag: \"e2fc17fb9c20f2e2\"\r\nExpires: Fri, 20 Mar 2015 08:43:28 "
      "GMT\r\nLast-Modified: Fri, 20 Mar 2015 08:42:28 GMT\r\nServer: Smartmet (08:11:19 "
      "Mar 10 2015)\r\nVary: Accept-Encoding\r\n\r\n";

  auto req = SmartMet::Spine::HTTP::parseResponse(raw_response);

  if (std::get<0>(req) == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    auto& response = std::get<1>(req);

    auto param = response->getHeader("Content-Length");
    if (!param)
    {
      TEST_FAILED("Header \"Content-Length\" not found.");
    }
    if (*param != "999")
    {
      TEST_FAILED("Incorrect results on parameter Name: \"" + *param + "\"");
    }

    if (response->getReasonPhrase() != "OK")
    {
      TEST_FAILED("Incorrect response reason phrase");
    }

    TEST_PASSED();
  }
  else
  {
    TEST_FAILED("Parse failed on response: " + raw_response);
  }
}

void caseinsensitivecomp()
{
  SmartMet::Spine::HTTP::CaseInsensitiveComp cmp;

  if (cmp("a", "") != false)
    TEST_FAILED("a > '' failed");
  if (cmp("", "b") != true)
    TEST_FAILED("'' < b failed");
  if (cmp("", "") != false)
    TEST_FAILED("'' == '' failed");

  if (cmp("a", "a") != false)
    TEST_FAILED("a == a failed");
  if (cmp("a", "b") != true)
    TEST_FAILED("a < b failed");
  if (cmp("b", "a") != false)
    TEST_FAILED("b > a failed");

  if (cmp("abba", "abba") != false)
    TEST_FAILED("abba == abba failed");
  if (cmp("abba1", "abba") != false)
    TEST_FAILED("abba1 > abba failed");
  if (cmp("abba", "abba2") != true)
    TEST_FAILED("abba < abba2 failed");
  if (cmp("abba1", "abba2") != true)
    TEST_FAILED("abba1 < abba2 failed");

  if (cmp("a", "A") != false)
    TEST_FAILED("a == a failed");
  if (cmp("a", "B") != true)
    TEST_FAILED("a < b failed");
  if (cmp("B", "a") != false)
    TEST_FAILED("b > a failed");

  if (cmp("A", "A") != false)
    TEST_FAILED("a == a failed");
  if (cmp("A", "b") != true)
    TEST_FAILED("a < b failed");
  if (cmp("b", "A") != false)
    TEST_FAILED("b > a failed");

  if (cmp("abba", "ABba") != false)
    TEST_FAILED("abba == abba failed");
  if (cmp("abba1", "aBBa") != false)
    TEST_FAILED("abba1 > abba failed");
  if (cmp("abbA", "abBa2") != true)
    TEST_FAILED("abba < abba2 failed");
  if (cmp("AbBa1", "abBA2") != true)
    TEST_FAILED("abba1 < abba2 failed");

  TEST_PASSED();
}

void root_options_request()
{
  std::string request = "OPTIONS * HTTP/1.1\r\n\r\n";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    if (req.second->toString() == request)
    {
      TEST_PASSED();
    }
    else
    {
      TEST_FAILED("Incorrect results on request: \n\"" + request + "\"\n\"" +
                  req.second->toString() + "\"");
    }
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void resource_options_request()
{
  std::string request = "OPTIONS /wfs HTTP/1.1\r\n\r\n";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    if (req.second->toString() == request)
    {
      TEST_PASSED();
    }
    else
    {
      TEST_FAILED("Incorrect results on request: \n\"" + request + "\"\n\"" +
                  req.second->toString() + "\"");
    }
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void post_urlencoded_tostring()
{
  // Test that toString() properly serializes POST parameters when Content-Type is application/x-www-form-urlencoded
  // Parse a POST request with form-urlencoded content type
  std::string request =
      "POST /test/server HTTP/1.0\r\nContent-Length: 52\r\nContent-Type: "
      "application/x-www-form-urlencoded\r\nFrom: tuomo.lauri@fmi.fi\r\nUser-Agent: "
      "FakeBrowser\r\n\r\nName=John+Doe&Age=28&Formula=a+%2B+b+%3D%3D+13%25%21";

  auto req = SmartMet::Spine::HTTP::parseRequest(request);

  if (req.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    // Verify that toString() recreates the request with properly encoded parameters in body
    std::string result = req.second->toString();

    // Verify that the result has POST method and proper structure
    if (result.find("POST /test/server HTTP/1.0") == std::string::npos)
    {
      TEST_FAILED("Result doesn't contain correct request line");
    }

    // Verify parameters are in the body (after the blank line separator)
    auto body_start = result.find("\r\n\r\n");
    if (body_start == std::string::npos)
    {
      TEST_FAILED("Result doesn't contain header-body separator");
    }

    std::string body = result.substr(body_start + 4);

    // Check that all three parameters are present in the body with proper encoding
    if (body.find("Name=John%20Doe") == std::string::npos)
    {
      TEST_FAILED("Parameter Name not found or incorrectly encoded in body: " + body);
    }
    if (body.find("Age=28") == std::string::npos)
    {
      TEST_FAILED("Parameter Age not found in body: " + body);
    }
    if (body.find("Formula=a%20%2B%20b%20%3D%3D%2013%25%21") == std::string::npos)
    {
      TEST_FAILED("Parameter Formula not found or incorrectly encoded in body: " + body);
    }

    // Verify Content-Type header is preserved
    if (result.find("Content-Type: application/x-www-form-urlencoded") == std::string::npos)
    {
      TEST_FAILED("Content-Type header not found or incorrect");
    }

    TEST_PASSED();
  }
  else
  {
    TEST_FAILED("Parse failed on request: " + request);
  }
}

void response_decoded_content_no_encoding()
{
  // Test getDecodedContent() when there's no Content-Encoding header
  SmartMet::Spine::HTTP::Response response;
  std::string content = "Hello, World!";
  response.setContent(content);
  response.setStatus(SmartMet::Spine::HTTP::Status::ok);

  std::string decoded = response.getDecodedContent();

  if (decoded == content)
  {
    TEST_PASSED();
  }
  else
  {
    TEST_FAILED("Decoded content doesn't match original: expected \"" + content + 
                "\", got \"" + decoded + "\"");
  }
}

void set_header_control_characters()
{
  // Control characters in header values must not be able to terminate the header line
  SmartMet::Spine::HTTP::Response response;
  response.setStatus(SmartMet::Spine::HTTP::Status::ok);
  const char raw[] = "a\r\nSet-Cookie: x=1\0b\x7f\tc";
  response.setHeader("X-Message", std::string(raw, sizeof(raw) - 1));
  auto value = response.getHeader("X-Message");
  if (!value)
    TEST_FAILED("Header not set");
  if (*value != std::string("a  Set-Cookie: x=1 b \tc"))
    TEST_FAILED("Control characters not replaced: '" + *value + "'");
  if (response.headersToString().find("\r\nSet-Cookie") != std::string::npos)
    TEST_FAILED("Header injection in serialized headers");
  TEST_PASSED();
}

void set_header_invalid_name()
{
  SmartMet::Spine::HTTP::Response response;
  for (const auto* name : {"", "X Name", "X-Name\r\nX-Other", "X:Name", "X-Name\n"})
  {
    try
    {
      response.setHeader(name, "value");
      TEST_FAILED(std::string("Invalid header name accepted: '") + name + "'");
    }
    catch (...)
    {
    }
  }
  response.setHeader("X-Valid_name.1~", "value");
  if (!response.getHeader("X-Valid_name.1~"))
    TEST_FAILED("Valid header name rejected");
  TEST_PASSED();
}

void response_decoded_content_identity()
{
  // Test getDecodedContent() when Content-Encoding is identity
  SmartMet::Spine::HTTP::Response response;
  std::string content = "Hello, World!";
  response.setContent(content);
  response.setHeader("Content-Encoding", "identity");
  response.setStatus(SmartMet::Spine::HTTP::Status::ok);

  std::string decoded = response.getDecodedContent();

  if (decoded == content)
  {
    TEST_PASSED();
  }
  else
  {
    TEST_FAILED("Decoded content doesn't match original: expected \"" + content + 
                "\", got \"" + decoded + "\"");
  }
}

void response_decoded_content_gzip()
{
  // Test getDecodedContent() with gzip encoding
  // This is actual gzip-compressed data for "Hello, World!"
  // Generated with: echo -n "Hello, World!" | gzip | xxd -i
  unsigned char gzip_data[] = {
    0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0xf3, 0x48,
    0xcd, 0xc9, 0xc9, 0xd7, 0x51, 0x08, 0xcf, 0x2f, 0xca, 0x49, 0x51, 0x04,
    0x00, 0xd0, 0xc3, 0x4a, 0xec, 0x0d, 0x00, 0x00, 0x00
  };
  unsigned int gzip_len = 33;

  SmartMet::Spine::HTTP::Response response;
  std::string compressedContent(reinterpret_cast<char*>(gzip_data), gzip_len);
  response.setContent(compressedContent);
  response.setHeader("Content-Encoding", "gzip");
  response.setStatus(SmartMet::Spine::HTTP::Status::ok);

  std::string decoded = response.getDecodedContent();
  std::string expected = "Hello, World!";

  if (decoded == expected)
  {
    TEST_PASSED();
  }
  else
  {
    TEST_FAILED("Gzip decoded content doesn't match expected: expected \"" + expected + 
                "\", got \"" + decoded + "\"");
  }
}

void response_parse_full()
{
  // Test parseResponseFull with body content
  std::string raw_response =
      "HTTP/1.0 200 OK\r\nContent-Length: 13\r\nContent-Type: text/plain\r\n\r\nHello, World!";

  auto result = SmartMet::Spine::HTTP::parseResponseFull(raw_response);

  if (result.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    auto& response = result.second;

    auto contentLength = response->getHeader("Content-Length");
    if (!contentLength || *contentLength != "13")
    {
      TEST_FAILED("Content-Length header not found or incorrect");
    }

    std::string content = response->getContent();
    if (content != "Hello, World!")
    {
      TEST_FAILED("Body content doesn't match expected: got \"" + content + "\"");
    }

    if (response->getStatus() != SmartMet::Spine::HTTP::Status::ok)
    {
      TEST_FAILED("Incorrect response status");
    }

    TEST_PASSED();
  }
  else
  {
    TEST_FAILED("Parse failed on response: " + raw_response);
  }
}

void response_parse_full_with_null_bytes()
{
  // Test parseResponseFull with binary content containing null bytes
  std::string raw_response = "HTTP/1.0 200 OK\r\nContent-Length: 10\r\nContent-Type: application/octet-stream\r\n\r\n";
  
  // Add binary data with null bytes: "AB\0CD\0EF\0GH"
  raw_response += std::string("AB\0CD\0EF\0GH", 10);

  auto result = SmartMet::Spine::HTTP::parseResponseFull(raw_response);

  if (result.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    auto& response = result.second;

    std::string content = response->getContent();
    
    // Verify the content length is correct (not truncated at null bytes)
    if (content.size() != 10)
    {
      TEST_FAILED("Content size incorrect: expected 10, got " + std::to_string(content.size()));
    }
    
    // Verify the actual content with null bytes
    std::string expected("AB\0CD\0EF\0GH", 10);
    if (content != expected)
    {
      TEST_FAILED("Binary content with null bytes doesn't match expected");
    }

    TEST_PASSED();
  }
  else
  {
    TEST_FAILED("Parse failed on response with binary content");
  }
}

// Minimal one-shot streamer for the content-length tests below.
class TestStreamer : public SmartMet::Spine::HTTP::ContentStreamer
{
 public:
  std::string getChunk() override
  {
    if (itsDone)
    {
      setStatus(StreamerStatus::EXIT_OK);
      return "";
    }
    itsDone = true;
    return "chunk";
  }

 private:
  bool itsDone = false;
};

void response_content_length_string()
{
  // A plain string response reports its real byte count.
  SmartMet::Spine::HTTP::Response response;
  response.setContent(std::string("Hello, World!"));
  response.setStatus(SmartMet::Spine::HTTP::Status::ok);

  if (response.getContentLength() == 13)
  {
    TEST_PASSED();
  }
  else
  {
    TEST_FAILED("Expected content length 13, got " +
                std::to_string(response.getContentLength()));
  }
}

void response_content_length_chunked_stream_is_zero()
{
  // A streamed response sent with chunked transfer encoding has no declared
  // length; getContentLength() must report 0 ("unknown"), NOT the internal
  // size_t(-1) sentinel that would corrupt access-log byte sums.
  SmartMet::Spine::HTTP::Response response;
  response.setContent(std::make_shared<TestStreamer>());
  response.setStatus(SmartMet::Spine::HTTP::Status::ok);

  if (!response.getChunked())
  {
    TEST_FAILED("Unsized streamer response should be marked chunked");
  }

  if (response.getContentLength() == 0)
  {
    TEST_PASSED();
  }
  else
  {
    TEST_FAILED("Chunked stream content length should be 0, got " +
                std::to_string(response.getContentLength()));
  }
}

void response_content_length_sized_stream()
{
  // A streamed response with an explicitly declared size keeps that size.
  SmartMet::Spine::HTTP::Response response;
  response.setContent(std::make_shared<TestStreamer>(), 1234);
  response.setStatus(SmartMet::Spine::HTTP::Status::ok);

  if (response.getContentLength() == 1234)
  {
    TEST_PASSED();
  }
  else
  {
    TEST_FAILED("Sized stream content length should be 1234, got " +
                std::to_string(response.getContentLength()));
  }
}

void response_stream_completion_handler()
{
  // The deferred access-log finalizer must: be absent by default, fire once
  // with the reported byte count and a reference to the response, and become
  // a no-op after firing (so the connection's success + error paths can both
  // call it safely).
  SmartMet::Spine::HTTP::Response response;
  response.setStatus(SmartMet::Spine::HTTP::Status::ok);

  if (response.hasStreamCompletionHandler())
    TEST_FAILED("Fresh response should have no stream completion handler");

  // No-op when unset must not throw.
  response.runStreamCompletionHandler(123);

  int calls = 0;
  std::size_t seen = 0;
  const SmartMet::Spine::HTTP::Response* seenResponse = nullptr;
  response.setStreamCompletionHandler(
      [&](const SmartMet::Spine::HTTP::Response& r, std::size_t bytesSent)
      {
        ++calls;
        seen = bytesSent;
        seenResponse = &r;
      });

  if (!response.hasStreamCompletionHandler())
    TEST_FAILED("Handler should be set after setStreamCompletionHandler");

  response.runStreamCompletionHandler(4096);
  response.runStreamCompletionHandler(9999);  // must be a no-op (run once)

  if (calls != 1)
    TEST_FAILED("Stream completion handler must fire exactly once, fired " +
                std::to_string(calls) + " times");
  if (seen != 4096)
    TEST_FAILED("Handler got wrong byte count: " + std::to_string(seen));
  if (seenResponse != &response)
    TEST_FAILED("Handler did not receive the originating response");
  if (response.hasStreamCompletionHandler())
    TEST_FAILED("Handler should be cleared after firing");

  TEST_PASSED();
}

// ----------------------------------------------------------------------
// parseOneRequest: reads a single message and reports what it consumed, so a
// connection can carry more than one request.
// ----------------------------------------------------------------------

namespace
{
std::string describe(SmartMet::Spine::HTTP::ParsingStatus status)
{
  switch (status)
  {
    case SmartMet::Spine::HTTP::ParsingStatus::COMPLETE:
      return "COMPLETE";
    case SmartMet::Spine::HTTP::ParsingStatus::INCOMPLETE:
      return "INCOMPLETE";
    case SmartMet::Spine::HTTP::ParsingStatus::FAILED:
      return "FAILED";
  }
  return "?";
}
}  // namespace

void parse_one_simple_get()
{
  const std::string buffer = "GET /a?x=1 HTTP/1.1\r\nHost: h\r\n\r\n";

  auto res = SmartMet::Spine::HTTP::parseOneRequest(buffer);

  if (res.status != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
    TEST_FAILED("Expected COMPLETE, got " + describe(res.status));
  if (res.consumed != buffer.size())
    TEST_FAILED("Consumed " + std::to_string(res.consumed) + ", expected " +
                std::to_string(buffer.size()));
  if (res.request->getResource() != "/a")
    TEST_FAILED("Wrong resource: " + res.request->getResource());
  if (!res.request->getParameter("x") || *res.request->getParameter("x") != "1")
    TEST_FAILED("Parameter x not parsed");

  TEST_PASSED();
}

void parse_one_leaves_pipelined_bytes()
{
  const std::string first = "GET /a HTTP/1.1\r\nHost: h\r\n\r\n";
  const std::string second = "GET /b HTTP/1.1\r\nHost: h\r\n\r\n";

  auto res = SmartMet::Spine::HTTP::parseOneRequest(first + second);

  if (res.status != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
    TEST_FAILED("Expected COMPLETE, got " + describe(res.status));
  if (res.consumed != first.size())
    TEST_FAILED("Consumed " + std::to_string(res.consumed) + ", expected " +
                std::to_string(first.size()));
  if (res.request->getResource() != "/a")
    TEST_FAILED("Wrong resource: " + res.request->getResource());
  if (res.request->getContentLength() != 0)
    TEST_FAILED("The second request leaked into the first one's body");

  // What is left must parse as the second request
  auto rest = SmartMet::Spine::HTTP::parseOneRequest((first + second).substr(res.consumed));
  if (rest.status != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE ||
      rest.request->getResource() != "/b")
    TEST_FAILED("Leftover bytes did not parse as the second request");

  TEST_PASSED();
}

void parse_one_content_length_body()
{
  const std::string buffer =
      "POST /a HTTP/1.1\r\nHost: h\r\nContent-Length: 5\r\n\r\nhelloGET /next HTTP/1.1\r\n\r\n";

  auto res = SmartMet::Spine::HTTP::parseOneRequest(buffer);

  if (res.status != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
    TEST_FAILED("Expected COMPLETE, got " + describe(res.status));
  if (res.request->getContent() != "hello")
    TEST_FAILED("Wrong body: '" + res.request->getContent() + "'");
  if (buffer.substr(res.consumed) != "GET /next HTTP/1.1\r\n\r\n")
    TEST_FAILED("Wrong leftover: '" + buffer.substr(res.consumed) + "'");

  TEST_PASSED();
}

void parse_one_incomplete_body()
{
  auto res = SmartMet::Spine::HTTP::parseOneRequest(
      "POST /a HTTP/1.1\r\nHost: h\r\nContent-Length: 10\r\n\r\nshort");

  if (res.status != SmartMet::Spine::HTTP::ParsingStatus::INCOMPLETE)
    TEST_FAILED("Expected INCOMPLETE, got " + describe(res.status));

  TEST_PASSED();
}

void parse_one_incomplete_head()
{
  auto res = SmartMet::Spine::HTTP::parseOneRequest("GET /a HTTP/1.1\r\nHos");

  if (res.status != SmartMet::Spine::HTTP::ParsingStatus::INCOMPLETE)
    TEST_FAILED("Expected INCOMPLETE, got " + describe(res.status));

  TEST_PASSED();
}

void parse_one_chunked_body()
{
  const std::string buffer =
      "POST /a HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n"
      "5\r\nhello\r\n6\r\n world\r\n0\r\n\r\n"
      "GET /next HTTP/1.1\r\n\r\n";

  auto res = SmartMet::Spine::HTTP::parseOneRequest(buffer);

  if (res.status != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
    TEST_FAILED("Expected COMPLETE, got " + describe(res.status));
  if (res.request->getContent() != "hello world")
    TEST_FAILED("Wrong decoded body: '" + res.request->getContent() + "'");
  if (buffer.substr(res.consumed) != "GET /next HTTP/1.1\r\n\r\n")
    TEST_FAILED("Wrong leftover: '" + buffer.substr(res.consumed) + "'");

  // The handler must see an ordinary body, not chunk framing
  if (res.request->getHeader("Transfer-Encoding"))
    TEST_FAILED("Transfer-Encoding survived decoding");
  auto len = res.request->getHeader("Content-Length");
  if (!len || *len != "11")
    TEST_FAILED("Content-Length not set to the decoded length");

  TEST_PASSED();
}

// Reading in pieces gives the same requests as parsing the whole buffer
void request_reader_pieces()
{
  using SmartMet::Spine::HTTP::ParsingStatus;

  const std::string head = "POST /a?x=1 HTTP/1.1\r\nHost: h\r\n";
  const std::string form = "Content-Type: application/x-www-form-urlencoded\r\n";
  const std::string chunked = "Transfer-Encoding: chunked\r\n\r\n";

  const std::vector<std::string> buffers = {
      "GET /a HTTP/1.1\r\nHost: h\r\n\r\nGET /b HTTP/1.1\r\nHost: h\r\n\r\n",
      head + "Content-Length: 5\r\n\r\nhelloGET /next HTTP/1.1\r\n\r\n",
      head + "Content-Length: 0\r\n\r\nGET /next HTTP/1.1\r\n\r\n",
      head + form + "Content-Length: 7\r\n\r\ny=2&z=3",
      head + chunked + "5\r\nhello\r\n6;e=1\r\n worl\r\r\n0\r\n\r\nGET /next HTTP/1.1\r\n\r\n",
      head + chunked + "5\r\n\r\n\r\n\r\r\n0\r\nX-Trailer: v\r\nY: w\r\n\r\nGET /n HTTP/1.1\r\n\r\n",
      head + form + chunked + "3\r\ny=2\r\n4\r\n&z=3\r\n0\r\n\r\n",
      head + chunked + "0\r\n\r\n",
      // Errors
      head + chunked + "5\r\nhelloXX0\r\n\r\n",
      head + chunked + "\r\n",
      head + chunked + "zz\r\n",
      head + "Content-Length: 5\r\n" + chunked + "0\r\n\r\n",
      head + "Content-Length: +5\r\n\r\nhello",
      head + "Transfer-Encoding: gzip\r\n\r\nhello",
      "NOSUCH /a HTTP/1.1\r\nHost: h\r\n\r\n",
      "this is not a request\r\n\r\n"};

  for (const auto& input : buffers)
  {
    // The requests in the buffer and the final status
    const auto describeAll = [&input](std::size_t step)
    {
      SmartMet::Spine::HTTP::RequestReader reader;
      std::string out;
      std::string buffer;
      std::size_t pos = 0;
      while (pos < input.size())
      {
        buffer.append(input, pos, step);
        pos += step;
        while (!buffer.empty())
        {
          auto res = reader.read(buffer);
          if (res.status == ParsingStatus::FAILED)
            return out + "FAILED";
          if (res.status == ParsingStatus::INCOMPLETE)
            break;
          out += res.request->toString() + "|" + res.request->getContent() + "|";
          buffer.erase(0, res.consumed);
        }
      }
      return out + "left:" + buffer;
    };

    // parseOneRequest called for the whole buffer
    std::string expected;
    std::string rest = input;
    while (!rest.empty())
    {
      auto res = SmartMet::Spine::HTTP::parseOneRequest(rest);
      if (res.status != ParsingStatus::COMPLETE)
        break;
      expected += res.request->toString() + "|" + res.request->getContent() + "|";
      rest.erase(0, res.consumed);
    }
    const bool failed = (!rest.empty() && SmartMet::Spine::HTTP::parseOneRequest(rest).status ==
                                              ParsingStatus::FAILED);
    expected += (failed ? "FAILED" : "left:" + rest);

    for (std::size_t step = 1; step <= input.size(); step++)
    {
      const auto result = describeAll(step);
      if (result != expected)
        TEST_FAILED("Pieces of " + std::to_string(step) + " bytes of\n" + input + "\ngave\n" + result +
                    "\ninstead of\n" + expected);
    }
  }

  // The header section is known to be complete before the body is
  SmartMet::Spine::HTTP::RequestReader reader;
  std::string buffer = head + "Content-Length: 5\r\n\r";
  if (reader.read(buffer).status != ParsingStatus::INCOMPLETE || reader.headComplete())
    TEST_FAILED("The header section should be incomplete");
  buffer += "\nhell";
  if (reader.read(buffer).status != ParsingStatus::INCOMPLETE || !reader.headComplete())
    TEST_FAILED("The header section should be complete");
  buffer += "o";
  if (reader.read(buffer).status != ParsingStatus::COMPLETE || reader.headComplete())
    TEST_FAILED("The request should be complete");

  TEST_PASSED();
}

void parse_one_chunked_with_extension_and_trailer()
{
  const std::string buffer =
      "POST /a HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n"
      "5;name=value\r\nhello\r\n0\r\nX-Trailer: v\r\n\r\n";

  auto res = SmartMet::Spine::HTTP::parseOneRequest(buffer);

  if (res.status != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
    TEST_FAILED("Expected COMPLETE, got " + describe(res.status));
  if (res.request->getContent() != "hello")
    TEST_FAILED("Wrong decoded body: '" + res.request->getContent() + "'");
  if (res.consumed != buffer.size())
    TEST_FAILED("Trailer section not consumed");

  TEST_PASSED();
}

void parse_one_chunked_incomplete()
{
  auto res = SmartMet::Spine::HTTP::parseOneRequest(
      "POST /a HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhel");

  if (res.status != SmartMet::Spine::HTTP::ParsingStatus::INCOMPLETE)
    TEST_FAILED("Expected INCOMPLETE, got " + describe(res.status));

  TEST_PASSED();
}

void parse_one_rejects_both_framings()
{
  auto res = SmartMet::Spine::HTTP::parseOneRequest(
      "POST /a HTTP/1.1\r\nHost: h\r\nContent-Length: 5\r\nTransfer-Encoding: chunked\r\n\r\n"
      "0\r\n\r\n");

  if (res.status != SmartMet::Spine::HTTP::ParsingStatus::FAILED)
    TEST_FAILED("Content-Length together with Transfer-Encoding must be rejected, got " +
                describe(res.status));

  TEST_PASSED();
}

void parse_one_rejects_conflicting_content_lengths()
{
  auto res = SmartMet::Spine::HTTP::parseOneRequest(
      "POST /a HTTP/1.1\r\nHost: h\r\nContent-Length: 5\r\nContent-Length: 6\r\n\r\nhello!");

  if (res.status != SmartMet::Spine::HTTP::ParsingStatus::FAILED)
    TEST_FAILED("Conflicting Content-Length must be rejected, got " + describe(res.status));

  TEST_PASSED();
}

void parse_one_accepts_identical_content_lengths()
{
  auto res = SmartMet::Spine::HTTP::parseOneRequest(
      "POST /a HTTP/1.1\r\nHost: h\r\nContent-Length: 5\r\nContent-Length: 5\r\n\r\nhello");

  if (res.status != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
    TEST_FAILED("Identical repeated Content-Length is allowed, got " + describe(res.status));
  if (res.request->getContent() != "hello")
    TEST_FAILED("Wrong body: '" + res.request->getContent() + "'");

  TEST_PASSED();
}

void parse_one_rejects_bad_content_length()
{
  // Note that "5 " is *not* in this list: RFC 9112 5 defines the whitespace
  // around a field value as framing, not as part of the value, so a trailing
  // space is legal and is checked separately below.
  const char* bad[] = {"+5", "0x5", "five", "-1", "", "5 5", "1e3"};

  for (const auto* value : bad)
  {
    auto res = SmartMet::Spine::HTTP::parseOneRequest(std::string("POST /a HTTP/1.1\r\nHost: h\r\n"
                                                                  "Content-Length: ") +
                                                      value + "\r\n\r\nhello");
    if (res.status != SmartMet::Spine::HTTP::ParsingStatus::FAILED)
      TEST_FAILED(std::string("Content-Length '") + value + "' must be rejected, got " +
                  describe(res.status));
  }

  // Surrounding whitespace is framing, not value, so this one is well formed
  auto ok = SmartMet::Spine::HTTP::parseOneRequest(
      "POST /a HTTP/1.1\r\nHost: h\r\nContent-Length: 5 \r\n\r\nhello");
  if (ok.status != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
    TEST_FAILED("Content-Length with trailing whitespace must be accepted, got " +
                describe(ok.status));
  if (ok.request->getContent() != "hello")
    TEST_FAILED("Wrong body: '" + ok.request->getContent() + "'");

  TEST_PASSED();
}

void parse_one_rejects_unknown_transfer_coding()
{
  auto res = SmartMet::Spine::HTTP::parseOneRequest(
      "POST /a HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: gzip\r\n\r\nxx");

  if (res.status != SmartMet::Spine::HTTP::ParsingStatus::FAILED)
    TEST_FAILED("A transfer coding we cannot decode must be rejected, got " +
                describe(res.status));

  TEST_PASSED();
}

void parse_one_rejects_line_folding()
{
  auto res = SmartMet::Spine::HTTP::parseOneRequest(
      "GET /a HTTP/1.1\r\nHost: h\r\nX-Foo: a\r\n  b\r\n\r\n");

  if (res.status != SmartMet::Spine::HTTP::ParsingStatus::FAILED)
    TEST_FAILED("Obsolete line folding must be rejected, got " + describe(res.status));

  TEST_PASSED();
}

void parse_one_head_method()
{
  auto res = SmartMet::Spine::HTTP::parseOneRequest("HEAD /a HTTP/1.1\r\nHost: h\r\n\r\n");

  if (res.status != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
    TEST_FAILED("Expected COMPLETE, got " + describe(res.status));
  if (res.request->getMethod() != SmartMet::Spine::HTTP::RequestMethod::HEAD)
    TEST_FAILED("Method is not HEAD");
  if (res.request->getMethodString() != "HEAD")
    TEST_FAILED("getMethodString() gave '" + res.request->getMethodString() + "'");

  TEST_PASSED();
}

void parse_one_optional_whitespace()
{
  // RFC 9112 5 allows any amount of whitespace after the colon, and an empty
  // value.  The original parser insisted on exactly one space and a non-empty
  // value.
  auto res = SmartMet::Spine::HTTP::parseOneRequest(
      "GET /a HTTP/1.1\r\nHost:h\r\nX-Pad:    spaced   \r\nX-Empty:\r\n\r\n");

  if (res.status != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
    TEST_FAILED("Expected COMPLETE, got " + describe(res.status));

  auto host = res.request->getHeader("Host");
  if (!host || *host != "h")
    TEST_FAILED("Host not parsed without a space after the colon");

  auto pad = res.request->getHeader("X-Pad");
  if (!pad || *pad != "spaced")
    TEST_FAILED("Surrounding whitespace not trimmed: '" + (pad ? *pad : std::string("(none)")) +
                "'");

  auto empty = res.request->getHeader("X-Empty");
  if (!empty || !empty->empty())
    TEST_FAILED("Empty header value not accepted");

  TEST_PASSED();
}

void parse_one_urlencoded_post()
{
  auto res = SmartMet::Spine::HTTP::parseOneRequest(
      "POST /a HTTP/1.1\r\nHost: h\r\nContent-Type: application/x-www-form-urlencoded\r\n"
      "Content-Length: 11\r\n\r\nx=1&y=hello");

  if (res.status != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
    TEST_FAILED("Expected COMPLETE, got " + describe(res.status));
  if (!res.request->hasParsedPostData())
    TEST_FAILED("POST data was not parsed");
  if (!res.request->getParameter("y") || *res.request->getParameter("y") != "hello")
    TEST_FAILED("POST parameter not available");

  TEST_PASSED();
}

void parse_one_garbled_head()
{
  auto res = SmartMet::Spine::HTTP::parseOneRequest("this is not a request\r\n\r\n");

  if (res.status != SmartMet::Spine::HTTP::ParsingStatus::FAILED)
    TEST_FAILED("Expected FAILED, got " + describe(res.status));

  TEST_PASSED();
}

void base64_data_url_with_plus()
{
  // "Pj4+" is base64 for ">>>". The plus sign may be sent as such or percent-encoded.
  for (const std::string payload : {"Pj4+", "Pj4%2B"})
  {
    auto parsed = SmartMet::Spine::HTTP::parseOneRequest("GET /x?img=data:text/plain;base64," +
                                                         payload + " HTTP/1.1\r\n\r\n");
    if (parsed.status != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
      TEST_FAILED("Failed to parse a request with base64 payload " + payload);

    auto img = parsed.request->getParameter("img");
    if (!img || *img != "data:,>>>")
      TEST_FAILED("Incorrect result for base64 payload " + payload + ": " + (img ? *img : ""));
  }

  TEST_PASSED();
}

void urldecode_invalid_hex()
{
  // strtol accepts leading white space and a sign, percent-encoding does not
  for (const std::string url : {"50% 5 off", "%-1", "%+f", "%zz", "%4", "%"})
  {
    auto result = SmartMet::Spine::HTTP::urldecode(url);
    if (result != url)
      TEST_FAILED("urldecode should not have altered '" + url + "'");
  }

  if (SmartMet::Spine::HTTP::urldecode("%41%2fb%2F") != "A/b/")
    TEST_FAILED("urldecode failed to decode '%41%2fb%2F'");

  TEST_PASSED();
}

void stock_reply_length_required()
{
  SmartMet::Spine::HTTP::Response response;
  response.setStatus(SmartMet::Spine::HTTP::Status::length_required, true);

  const std::string content = response.getContent();
  if (content.find("411 Length Required") == std::string::npos)
    TEST_FAILED("Incorrect stock reply for 411 Length Required: " + content);

  TEST_PASSED();
}

void tostring_encodes_parameter_names()
{
  // Parameter names are percent-decoded when parsed, so they must be encoded
  // again when the request is serialised, like getURI() does.
  auto parsed = SmartMet::Spine::HTTP::parseOneRequest("GET /x?a%26b=1 HTTP/1.1\r\n\r\n");
  if (parsed.status != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
    TEST_FAILED("Failed to parse a request with an encoded parameter name");

  if (parsed.request->toString() != "GET /x?a%26b=1 HTTP/1.1\r\n\r\n")
    TEST_FAILED("Parameter name was not encoded by toString(): " + parsed.request->toString());

  if (parsed.request->getQueryString() != "?a%26b=1")
    TEST_FAILED("Parameter name was not encoded by getQueryString(): " +
                parsed.request->getQueryString());

  // A decoded CR LF in a name must not end the request line
  parsed = SmartMet::Spine::HTTP::parseOneRequest("GET /x?a%0D%0AX:%20y=1 HTTP/1.1\r\n\r\n");
  if (parsed.status != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
    TEST_FAILED("Failed to parse a request with CR LF in a parameter name");

  if (parsed.request->toString().find("\r\nX: y") != std::string::npos)
    TEST_FAILED("CR LF in a parameter name was written as such by toString()");

  TEST_PASSED();
}

void response_unknown_status_code()
{
  // A status code not known to the server is changed to 502 Bad Gateway
  try
  {
    auto res = SmartMet::Spine::HTTP::parseResponse(
        "HTTP/1.1 206 Partial Content\r\nContent-Length: 0\r\n\r\n");

    if (std::get<0>(res) != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
      TEST_FAILED("Failed to parse a response with status code 206");

    if (std::get<1>(res)->getStatus() != SmartMet::Spine::HTTP::Status::bad_gateway)
      TEST_FAILED("Expected status 502 for a response with an unknown status code");

    auto full = SmartMet::Spine::HTTP::parseResponseFull(
        "HTTP/1.1 206 Partial Content\r\nContent-Length: 0\r\n\r\n");

    if (full.first != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
      TEST_FAILED("Failed to fully parse a response with status code 206");

    if (full.second->getStatus() != SmartMet::Spine::HTTP::Status::bad_gateway)
      TEST_FAILED("Expected status 502 for a fully parsed response with an unknown status code");
  }
  catch (...)
  {
    TEST_FAILED("Parsing a response with an unknown status code threw an exception");
  }

  TEST_PASSED();
}

void empty_header_value()
{
  // A header with an empty value is valid, and the server writes such headers itself
  SmartMet::Spine::HTTP::Response response;
  response.setStatus(SmartMet::Spine::HTTP::Status::ok);
  response.setHeader("X-Test", "");
  response.setHeader("X-Other", "value");

  auto res = SmartMet::Spine::HTTP::parseResponse(response.toString());
  if (std::get<0>(res) != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
    TEST_FAILED("Failed to parse a response with an empty header value");
  auto value = std::get<1>(res)->getHeader("X-Test");
  if (!value || !value->empty())
    TEST_FAILED("Expected an empty value for header X-Test of the response");
  value = std::get<1>(res)->getHeader("X-Other");
  if (!value || *value != "value")
    TEST_FAILED("Expected 'value' for header X-Other of the response");

  auto parsed = SmartMet::Spine::HTTP::parseOneRequest(
      "GET /x HTTP/1.1\r\nX-Test: \r\nX-Other: value\r\n\r\n");
  if (parsed.status != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
    TEST_FAILED("Failed to parse a request with an empty header value");
  value = parsed.request->getHeader("X-Test");
  if (!value || !value->empty())
    TEST_FAILED("Expected an empty value for header X-Test of the request");
  value = parsed.request->getHeader("X-Other");
  if (!value || *value != "value")
    TEST_FAILED("Expected 'value' for header X-Other of the request");

  TEST_PASSED();
}

void response_without_reason_phrase()
{
  // The reason phrase may be empty, and some servers leave out the space before it too
  for (const std::string raw : {"HTTP/1.1 200 \r\nContent-Length: 2\r\n\r\nOK",
                                "HTTP/1.1 200\r\nContent-Length: 2\r\n\r\nOK"})
  {
    auto res = SmartMet::Spine::HTTP::parseResponse(raw);
    if (std::get<0>(res) != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
      TEST_FAILED("Failed to parse response " + raw);
    const auto& response = std::get<1>(res);
    if (!response->getReasonPhrase().empty())
      TEST_FAILED("Expected an empty reason phrase, got '" + response->getReasonPhrase() + "'");
    auto value = response->getHeader("Content-Length");
    if (!value || *value != "2")
      TEST_FAILED("Expected Content-Length 2 from response " + raw);
    if (std::string(std::get<2>(res), raw.cend()) != "OK")
      TEST_FAILED("Expected content OK from response " + raw);
  }
  TEST_PASSED();
}

void form_content_type_with_whitespace()
{
  // Optional whitespace is allowed before the parameters of a media type
  auto parsed = SmartMet::Spine::HTTP::parseOneRequest(
      "POST /x HTTP/1.1\r\n"
      "Content-Type: application/x-www-form-urlencoded ; charset=UTF-8\r\n"
      "Content-Length: 3\r\n"
      "\r\n"
      "a=1");

  if (parsed.status != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
    TEST_FAILED("Failed to parse a form encoded POST request");

  auto value = parsed.request->getParameter("a");
  if (!value || *value != "1")
    TEST_FAILED("The body was not parsed when Content-Type has whitespace before ';'");

  TEST_PASSED();
}

void parse_one_urlencoded_post_names()
{
  // Parameter names of a form encoded body are decoded like those of a query string
  auto parsed = SmartMet::Spine::HTTP::parseOneRequest(
      "POST /x HTTP/1.1\r\n"
      "Content-Type: application/x-www-form-urlencoded\r\n"
      "Content-Length: 8\r\n"
      "\r\n"
      "a%2Db=1&");

  if (parsed.status != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
    TEST_FAILED("Failed to parse a form encoded POST request");

  auto value = parsed.request->getParameter("a-b");
  if (!value || *value != "1")
    TEST_FAILED("The parameter name of a form encoded body was not decoded");

  if (parsed.request->getParameterCount() != 1)
    TEST_FAILED("Expected one parameter, got " +
                std::to_string(parsed.request->getParameterCount()));

  // An empty body has no parameters
  parsed = SmartMet::Spine::HTTP::parseOneRequest(
      "POST /x HTTP/1.1\r\n"
      "Content-Type: application/x-www-form-urlencoded\r\n"
      "Content-Length: 0\r\n"
      "\r\n");

  if (parsed.status != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
    TEST_FAILED("Failed to parse a form encoded POST request with an empty body");

  if (parsed.request->getParameterCount() != 0)
    TEST_FAILED("Expected no parameters for an empty body, got " +
                std::to_string(parsed.request->getParameterCount()));

  TEST_PASSED();
}

void parse_one_empty_parameter_name()
{
  // A parameter with an empty name is ignored, it does not make the request invalid
  for (const std::string query : {"a=1&=2&b=3", "=2&a=1&b=3", "a=1&b=3&=", "a=1&&b=3&"})
  {
    auto parsed =
        SmartMet::Spine::HTTP::parseOneRequest("GET /x?" + query + " HTTP/1.1\r\n\r\n");

    if (parsed.status != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
      TEST_FAILED("Failed to parse query string '" + query + "'");

    auto a = parsed.request->getParameter("a");
    auto b = parsed.request->getParameter("b");
    if (!a || *a != "1" || !b || *b != "3" || parsed.request->getParameterCount() != 2)
      TEST_FAILED("Incorrect parameters for query string '" + query + "'");
  }

  TEST_PASSED();
}

class tests : public tframe::tests
{
  virtual const char* error_message_prefix() const { return "\n\t"; }
  void test(void)
  {
    TEST(caseinsensitivecomp);
    TEST(noheaders);
    TEST(spaces);
    TEST(testplus);
    TEST(emptyparampair);
    TEST(emptyparam);
    TEST(emptyrequest);
    TEST(emptylastparam);
    TEST(obfuscated_header);
    TEST(qquery);
    TEST(qquerylua);
    TEST(encodequery);
    TEST(withheaders);
    TEST(headersandcontent);
    TEST(post);
    TEST(postwitharguments);
    TEST(urlencoded);
    TEST(multipleget);
    TEST(complexurlencoded);
    TEST(responseparse);
    TEST(custom_status_serialization);
    TEST(custom_status_recovery_parse_response);
    TEST(custom_status_recovery_parse_response_full);
    TEST(custom_status_no_header_stays_service_unavailable);
    TEST(custom_status_unknown_header_value_ignored_with_warning);
    TEST(hexresponseparse);
    TEST(extendedresponseparse);
    TEST(caseinsensitiveheaders);
    TEST(caseinsensitiveurlencoded);
    TEST(postandget);
    TEST(flagparam);
    TEST(root_options_request);
    TEST(resource_options_request);
    TEST(post_urlencoded_tostring);
    TEST(response_decoded_content_no_encoding);
    TEST(response_decoded_content_identity);
    TEST(set_header_control_characters);
    TEST(set_header_invalid_name);
    TEST(response_decoded_content_gzip);
    TEST(response_parse_full);
    TEST(response_parse_full_with_null_bytes);
    TEST(response_content_length_string);
    TEST(response_content_length_chunked_stream_is_zero);
    TEST(response_content_length_sized_stream);
    TEST(response_stream_completion_handler);
    TEST(parse_one_simple_get);
    TEST(parse_one_leaves_pipelined_bytes);
    TEST(parse_one_content_length_body);
    TEST(parse_one_incomplete_body);
    TEST(parse_one_incomplete_head);
    TEST(parse_one_chunked_body);
    TEST(parse_one_chunked_with_extension_and_trailer);
    TEST(parse_one_chunked_incomplete);
    TEST(parse_one_rejects_both_framings);
    TEST(parse_one_rejects_conflicting_content_lengths);
    TEST(parse_one_accepts_identical_content_lengths);
    TEST(parse_one_rejects_bad_content_length);
    TEST(parse_one_rejects_unknown_transfer_coding);
    TEST(parse_one_rejects_line_folding);
    TEST(parse_one_head_method);
    TEST(parse_one_optional_whitespace);
    TEST(parse_one_urlencoded_post);
    TEST(parse_one_garbled_head);
    TEST(request_reader_pieces);
    TEST(base64_data_url_with_plus);
    TEST(urldecode_invalid_hex);
    TEST(stock_reply_length_required);
    TEST(tostring_encodes_parameter_names);
    TEST(response_unknown_status_code);
    TEST(parse_one_urlencoded_post_names);
    TEST(parse_one_empty_parameter_name);
    TEST(empty_header_value);
    TEST(form_content_type_with_whitespace);
    TEST(response_without_reason_phrase);
  }
};
}  // namespace HTTPTest

int main()
{
  std::cout << std::endl << "HTTP tester" << std::endl << "========================" << std::endl;
  HTTPTest::tests t;
  return t.run();
}
