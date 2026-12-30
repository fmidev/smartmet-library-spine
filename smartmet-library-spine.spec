%define DIRNAME spine
%define LIBNAME smartmet-spine
%define SPECNAME smartmet-library-%{DIRNAME}
Summary: SmartMet Server core helper classes
Name: %{SPECNAME}
Version: 26.12.30
Release: 1%{?dist}.fmi
License: MIT
Group: BrainStorm/Development
URL: https://github.com/fmidev/smartmet-library-spine
Source0: %{name}.tar.gz
BuildRoot: %{_tmppath}/%{name}-%{version}-%{release}-root-%(%{__id_u} -n)

%if 0%{rhel} >= 8
Requires: mariadb-connector-c
#TestRequires: mariadb-connector-c
#TestRequires: smartmet-uplot
%else
Requires: mariadb-libs
#TestRequires: mariadb-devel
%endif

%if 0%{?rhel} && 0%{rhel} < 9
%define smartmet_boost boost169
%else
%define smartmet_boost boost
%endif

%define smartmet_fmt_min 12.0.0
%define smartmet_fmt_max 13.0.0
%define smartmet_fmt fmt-libs >= %{smartmet_fmt_min}, fmt-libs < %{smartmet_fmt_max}
%define smartmet_fmt_devel fmt-devel >= %{smartmet_fmt_min}, fmt-devel < %{smartmet_fmt_max}

BuildRequires: %{smartmet_boost}-chrono
BuildRequires: %{smartmet_boost}-devel
BuildRequires: %{smartmet_boost}-timer
BuildRequires: ctpp2-devel
BuildRequires: dtl
BuildRequires: %{smartmet_fmt_devel}
BuildRequires: gcc-c++
BuildRequires: gdal312-devel
BuildRequires: glibc-devel
BuildRequires: jsoncpp-devel >= 1.8.4
BuildRequires: libconfig17 >= 1.7.3
BuildRequires: libconfig17-devel >= 1.7.3
BuildRequires: double-conversion-devel
BuildRequires: libicu-devel
BuildRequires: libbacktrace-devel
BuildRequires: make
BuildRequires: mariadb-devel
BuildRequires: fontconfig-devel
BuildRequires: ImageMagick-c++-devel
BuildRequires: rpm-build
BuildRequires: smartmet-library-gis-devel >= 26.12.21-2
BuildRequires: smartmet-library-macgyver-devel >= 26.12.11
BuildRequires: smartmet-library-newbase-devel >= 26.12.3
BuildRequires: smartmet-library-regression >= 26.10.24
BuildRequires: smartmet-utils-devel >= 26.9.3

# OpenTelemetry C++ SDK (https://github.com/fmidev/opentelemetry-cpp); the Makefile
# enables SMARTMET_SPINE_OPENTELEMETRY when it is installed. The SONAME is major.minor,
# so spine must be rebuilt after a minor upgrade of opentelemetry-cpp.
BuildRequires: opentelemetry-cpp-devel >= 1.29.0
Requires: opentelemetry-cpp >= 1.29.0

%if 0%{?rhel} && 0%{rhel} == 8
Requires: libpqxx >= 1:7.7.0, libpqxx < 1:7.8.0
BuildRequires: libpqxx-devel >= 1:7.7.0, libpqxx-devel < 1:7.8.0
#TestRequires: libpqxx-devel >= 1:7.7.0, libpqxx-devel < 1:7.8.0
%else
%if 0%{?rhel} && 0%{rhel} == 9
Requires: libpqxx >= 1:7.9.0, libpqxx < 1:7.10.0
BuildRequires: libpqxx-devel >= 1:7.9.0, libpqxx-devel < 1:7.10.0
#TestRequires: libpqxx-devel >= 1:7.9.0, libpqxx-devel < 1:7.10.0
%else
%if 0%{?rhel} && 0%{rhel} >= 10
Requires: libpqxx >= 1:7.10.0, libpqxx < 1:7.11.0
BuildRequires: libpqxx-devel >= 1:7.10.0, libpqxx-devel < 1:7.11.0
#TestRequires: libpqxx-devel >= 1:7.10.0, libpqxx-devel < 1:7.11.0
%else
Requires: libpqxx
BuildRequires: libpqxx-devel
#TestRequires: libpqxx-devel
%endif
%endif
%endif

Requires: %{smartmet_boost}-chrono
Requires: %{smartmet_boost}-iostreams
Requires: %{smartmet_boost}-program-options
Requires: %{smartmet_boost}-regex
Requires: %{smartmet_boost}-system
Requires: %{smartmet_boost}-thread
Requires: %{smartmet_boost}-timer
Requires: ctpp2
Requires: %{smartmet_fmt}
Requires: gdal312-libs
Requires: hdf5
Requires: jsoncpp >= 1.8.4
Requires: libconfig17 >= 1.7.3
Requires: libicu
Requires: smartmet-uplot
Requires: libbacktrace
Requires: double-conversion
Requires: smartmet-library-gis >= 26.12.21-2
Requires: smartmet-library-macgyver >= 26.12.11
Requires: smartmet-library-newbase >= 26.12.3
Requires: smartmet-timezones >= 24.5.27
#TestRequires: bzip2-devel
#TestRequires: gcc-c++
#TestRequires: gdal312-devel
#TestRequires: jsoncpp-devel >= 1.8.4
#TestRequires: make
#TestRequires: smartmet-library-regression >= 26.10.24
#TestRequires: ImageMagick-c++-devel
#TestRequires: zlib-devel
#TestRequires: fontconfig-devel
#TestRequires: smartmet-library-macgyver-devel >= 26.12.3-3
Obsoletes: libsmartmet-brainstorm-spine < 16.11.1
Obsoletes: libsmartmet-brainstorm-spine-debuginfo < 16.11.1

%description
FMI BrainStorm Spinal Cord Library

%package -n %{SPECNAME}-devel
Summary: SmartMet Spine development files
Group: SmartMet/Development
Requires: %{smartmet_boost}-devel
Requires: dtl
Requires: smartmet-library-macgyver-devel >= 26.12.11
Requires: smartmet-library-gis-devel >= 26.12.21-2
Requires: smartmet-library-newbase-devel >= 26.12.3
Requires: libconfig17-devel
Requires: %{SPECNAME} = %{version}-%{release}
Requires: jsoncpp-devel
Requires: opentelemetry-cpp-devel
# Require for compatibility: earlier smartmet-plugin-test was part of smartmet-library-spine-devel
Obsoletes: libsmartmet-brainstorm-spine-devel < 16.11.1
%description -n %{SPECNAME}-devel
SmartMet Spine development files

%package -n %{SPECNAME}-plugin-test
Summary: SmartMet Spine development files: plugin test program
Group: SmartMet/Development
Requires: libconfig17
Requires: ImageMagick-c++
Requires: smartmet-library-regression >= 26.10.24
Requires: %{SPECNAME} = %{version}-%{release}
%description -n %{SPECNAME}-plugin-test
SmartMet Spine development files: plugin test program

%prep
rm -rf $RPM_BUILD_ROOT

%setup -q -n %{SPECNAME}

%build
make %{_smp_mflags}

%install
%makeinstall

%clean
# rm -rf $RPM_BUILD_ROOT

%files
%defattr(0755,root,root,0755)
%{_libdir}/lib%{LIBNAME}.so
%defattr(0644,root,root,0755)
%{_datadir}/smartmet/explorer
%dir %{_datadir}/smartmet/config-schema
%{_datadir}/smartmet/config-schema/spine.json

%files -n %{SPECNAME}-devel
%defattr(0644,root,root,0755)
%{_includedir}/smartmet/%{DIRNAME}
%defattr(0775,root,root,0775)
%{_bindir}/cfgvalidate

%files -n %{SPECNAME}-plugin-test
%{_bindir}/smartmet-plugin-test

%changelog
* Wed Dec 30 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.30-1.fmi
- Added Reactor::reportActiveRequests for printing the URLs and durations of the active requests to stderr when requests are rejected due to high load
- Added the setting activerequests.high_load_report_interval (default 300 seconds, 0 disables) and the option --highloadreportinterval for limiting how often the report is printed
- ABI changed: Options and Reactor have new members

* Mon Dec 28 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.28-2.fmi
- The plugin and engine lists are locked: admin requests could read them while plugins were still being loaded or shut down
- Handlers are added and removed with the logging mutex locked: changing the logging mode could read a handler being removed
- The log cleaning time and the plugin initialization flag are thread safe

* Mon Dec 28 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.28-1.fmi
- Failed writes no longer stop the file cache from being written
- The OpenTelemetry metrics export is stopped before plugins and engines are deleted
- The reasons of failed admin requests are reported to the client and the log

* Sat Dec 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.26-2.fmi
- PUT, DELETE and PATCH requests are answered with 405 Method Not Allowed and an Allow header
- Added the HTTP status codes 405 and 406
- OPTIONS responses list HEAD as an allowed method

* Sat Dec 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.26-1.fmi
- Added HTTP::RequestReader, which reads a request arriving in pieces without starting over for each piece
- Serialized POST requests keep the URL parameters when the body is not a form
- Added Reactor::tryGetActiveRequests(), which does not wait for the lock

* Fri Dec 25 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.25-1.fmi
- Added Reactor::completedRequestCount(), which tells how many requests have completed

* Thu Dec 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.24-1.fmi
- Added Reactor::activeRequestCount(), which tells the number of active requests without copying them

* Mon Dec 21 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.21-1.fmi
- Register the GDAL drivers through Fmi::gdalRegisterAll(): concurrent GDALAllRegister() calls from parallel engine and plugin threads corrupted the heap
- Link with smartmet-library-gis for it

* Mon Dec 14 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.12.14-1.fmi
- Let the active requests limit rise under load after the start

* Sat Dec 12 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.12-2.fmi
- Handler views removed when a plugin is reloaded are kept alive, since requests may still be using them
- Stop the access log cleaner thread before the content handler map is destroyed
- Logged request ranges cover only the requests logged before the range was taken
- Atomic logging status flag

* Sat Dec 12 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.12-1.fmi
- CRSRegistry clones and exports the shared spatial references under a lock, since GDAL may modify them even in const use

* Fri Dec 11 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.11-1.fmi
- Config hashes use the OpenSSL EVP interface (SHA256_* is deprecated in OpenSSL 3); the hashes are unchanged
- OpenAPI definition uses Fmi::AtomicSharedPtr instead of the deprecated std::atomic_load/store
- Removed a misleading defaulted move assignment
- OpenTelemetry spans have the request path in url.path and the query in url.query, with secret parameter values redacted
- Fixed undefined behaviour when no catch-all handler is set
- Removed redundant destructor declarations

* Wed Dec 9 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.9-1.fmi
- smartmet-plugin-test marks passed tests which verified an error response, and reminds that the exceptions logged for them are expected

* Tue Dec 8 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.8-2.fmi
- Integer table cells are formatted with Fmi::to_string, which is about five times faster than std::to_string on RHEL8

* Tue Dec  8 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.12.8-1.fmi
- Repackage

* Fri Dec 04 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.4-1.fmi
- Added a schema of the configuration settings, installed as /usr/share/smartmet/config-schema/spine.json (the settings spine reads from the server's main configuration file)

* Thu Dec 3 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.3-3.fmi
- Table formatter fixes: escaping in xml, wxml, html, debug, php and JSON output, CSV quoting as in RFC 4180, checks for too few column names, default XML tag and wxml schema
- JsonCache notices a file rewritten within the same second

* Thu Dec 3 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.3-2.fmi
- HTTP parsing fixes: parameter name encoding and decoding, empty parameter names and header values, Content-Type parameters, response reason phrases, 502 for unknown status codes
- Access log encodes control characters and spaces of API keys, logs repeated fmi-apikey parameters, failed requests are counted as completed
- Configuration fixes: relative paths, variables naming top level settings, host specific configfile overrides, MultiLanguageStringArray defaults and plain arrays, CRSRegistry::register_wkt axis order
- Rebuilt to include the ThreadPool, WorkQueue and WorkerPool fixes of macgyver 26.12.3-3

* Thu Dec 3 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.3-1.fmi
- Reject trailing garbage in relative times parsed by string2ptime
- Repackaged due to the ABI change of the date library in macgyver

* Wed Dec 2 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.2-1.fmi
- Fixed HTTP request handling: base64 data URLs with a plus sign, white space or a sign
  accepted as hex digits in urldecode, and the stock reply for 411 Length Required
- Fixed a use after free in JSON expansion when a qid object is replaced, and a stack
  overflow from a cyclic json: include
- Fixed a stray </location> at the start of paged wxml output
- Fixed configuration handling: endless recursion in MultiLanguageString for a plain
  string, get_config_param returning true for a missing nested path, 64-bit integer
  settings and negative lower limits in range checks of unsigned values
- Fixed an int overflow of large relative offsets in string2ptime
- The short options -N and -Q of the slow pool work again
- Fixed removing and registering admin request handlers, the title in the basemap JSON is
  escaped, TcpMultiQuery reports the real error of a failed query and a failed 3D
  transformation reports the z coordinate

* Mon Nov 30 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.30-1.fmi
- GDAL error messages are now included in the exceptions thrown when a GDAL call fails

* Thu Nov 26 2026 Andris Pavēnis <andris.pavenis@fmi.fi> - 26.11.26-1.fmi
- Improve support of request cancelation (timeout, dropped connections)

* Thu Nov 19 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.19-1.fmi
- Fixed the body of the stock 431 reply, which said "Internal Server Error"
- Added HandlerView::logRejectedRequest for writing requests the server rejects before
  they reach a handler to the access log of the handler
- Fixed the data explorer on backends: its scripts, styles and data files under
  /api/explorer/ returned 404

* Fri Nov 13 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.13-1.fmi
- Include cleanup: headers include what they use and prefer forward declarations,
  unnecessary includes removed. No functional changes, but code using these headers may
  need to add includes it used to get indirectly

* Wed Nov 11 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.11-3.fmi
- Fixed typos in messages, comments and identifiers

* Wed Nov 11 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.11.10-3.fmi
- Bug fix for face condition in destructor of SmartMetCache
- Update ContentHandlerMap::HandlerOptions to decrease need for plugin repackaging
  when adding new data fields
- Added Doxygen example for addSupportedPostContentTypes

* Tue Nov 10 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.11.10-2.fmi
- Build with OpenTelemetry using the opentelemetry-cpp RPM and its pkg-config modules
- Fixed the OpenTelemetry code to compile against the SDK (versioned namespace, nostd::shared_ptr,
  observer result variant, moved headers, steady-clock span end time, Fmi::DateTime conversion)
- Fixed OTelMetricsExporter::stop() destroying the metric callbacks' context before the final collection
- All URI handlers share one OpenTelemetry tracer provider, so the server has one span exporter
  and batch thread instead of one per handler
- New setting opentelemetry.traces (default true); false exports only metrics, e.g. to Prometheus

* Tue Nov 10 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.11.10-1.fmi
- ContentHandlerMap: add new API for adding context handlers (not yet ABI change)

* Sat Nov 7 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.7-1.fmi
- Initialize member variables that some constructors left uninitialized

* Fri Nov 6 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.6-2.fmi
- Narrower includes in Reactor.h, HTTP.h and SmartMetEngine.h to reduce compiler memory use
- Reactor layout changes with the new macgyver AsyncTaskGroup (ABI change)

* Fri Nov 6 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.6-1.fmi
- smartmet-plugin-test: the waitforready admin request comes from 127.0.0.1 like the
  test requests, the admin IP filter now accepts only local and private networks by default
- IPFilterTest: expectations follow the loopback rule of resolveClientIP

* Thu Nov 5 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.5-1.fmi
- resolveClientIP trusts a loopback-reported hop only when the reporting peer is itself loopback
- Repeated request header lines are combined into one field value (RFC 9110 5.3)
- Reject header field names that contain whitespace before the colon
- Admin responses use Cache-Control: private, no-store
- The admin IP filter defaults to the private networks when a password is set without ip_filters

* Wed Nov  4 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.11.4-1.fmi
- Initial request cancelation support

* Wed Oct 28 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.28-2.fmi
- Data explorer: a Precision choice of the output; the charts and other drawn views draw the request in the precision of the data (auto or full) while the table, the response and the values under the pointer keep the precision of the request

* Wed Oct 28 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.28-1.fmi
- Data explorer: the levels and ensemble members of parameters named by mapping names (air_pressure for P-PA), mapping names kept in the parameter keys, the control forecast and the perturbations of an ensemble as one choice, and a hint when every point of an area would be a series of each member

* Mon Oct 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.26-1.fmi
- API catalog: the explorer defaults, catalog parsing and explorer file loading split into smaller functions

* Sun Oct 25 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.25-4.fmi
- Admin packages and changelog tables format all values as text, a commit hash such as
  827911185398 is no longer output as a number (Table::setTextColumns)

* Sun Oct 25 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.25-3.fmi
- The data explorer is private: not announced to frontends, and only for the clients of
  api_catalog.explorer_ip_filters (default the local and private networks)
- ABI change: OpenAPI::CatalogSettings has explorer_ip_filter (rebuild the frontend plugin)
- Data explorer: grid producers link to grid-gui when the server allows it

* Sun Oct 25 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.25-2.fmi
- RoadWaWa is a data derived parameter (BRAINSTORM-2786)

* Sun Oct 25 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.25-1.fmi
- Explorer: Combine draws the parameters of a unit in one chart, a second unit on a right axis
- Explorer: the line under the pointer is not searched for among more than 100 lines, and the chart says so

* Sat Oct 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.24-1.fmi
- CORS preflight responses allow only the supported request headers and vary by Origin
- API catalog, documentation and explorer pages are sent with Referrer-Policy: same-origin

* Fri Oct 23 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.23-1.fmi
- Data explorer: WKT locations (POINT, MULTIPOINT, LINESTRING, POLYGON and their multi forms),
  drawn on the map; a drawn point, path, box or radius is converted to WKT
- Data explorer: one value of an area for each parameter, computed by the server with a function
  chosen per parameter (mean, a circular mean for directions, minimum, maximum, ...), also for
  the meta parameters that differ from point to point (dark, sun elevation, ...)
- Data explorer: an address changed within the page opens its state; a producer named in
  another case or with a source it does not have is found and the link corrected
- Data explorer: the missing parts of a request are translated
- Data explorer: EDR and Coverages links with levels open again
- Data explorer: the start and end of a TimeSeries request relative to now or to the data
  (-1h, +24h, now, the end of the data, a number of steps), kept as such in the request
- Data explorer: geoid locations (a place name typed gives its geoid) and the default producer
  of the server
- Data explorer: parameter expressions written as in a request (functions, grid expressions,
  aliases), sent as such and shown under their aliases
- Data explorer: time steps of 1, 5 and 15 minutes, and any step of a link
- Data explorer: other options of a request (hour, numberofstations, heights, ...) written as in its
  query string, replacing those of the page

* Tue Oct 20 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.20-2.fmi
- Data explorer: the period is kept within the data of the producer, run or collection: the
  calendar offers only its days, other times are moved to its ends, and the end stays after the start

* Tue Oct 20 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.20-1.fmi
- Data explorer: Copy URL and the code Copy button work on plain HTTP pages too, where browsers
  have no Clipboard API, and tell whether the copy succeeded

* Mon Oct 19 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.19-3.fmi
- New admin request what=changelog: the recent changelog entries of the loaded SmartMet packages
  from the rpm database, newest first (days=N, default 30, 0 for all; package=name)

* Mon Oct 19 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.19-2.fmi
- Data explorer: the points of a result on the map are cleared with a new selection or location type
- Data explorer: Reset clears the choices and the remembered settings except the API key
- Data explorer: the producer or collection is chosen before the parameters
- Data explorer: an enlarge button opens the map over the page; the detailed Natural Earth 1:10m
  basemap-10m.json is drawn on enlarged maps and when zoomed in
- api_catalog.basemap and basemap_detail read the background maps from OGR data sources
  (shapefiles, PostGIS) instead of the files; ABI change in CatalogSettings (rebuild frontend)

* Mon Oct 19 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.19-1.fmi
- Data explorer: place and area names are suggested while typed (from <ts_url>/api/places and /api/areas)
- Data explorer: the chosen levels of grid parameter keys are levels of the rows, so three or more give
  the vertical views; levels and ensemble members are no longer counted as locations
- Data explorer: a grid request without chosen levels is told to give the default level of each parameter

* Mon Oct 19 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.17-2.fmi
- Repackaged: simultaneous CI runs corrupted the 26.10.17-1 RPMs
* Sat Oct 17 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.17-1.fmi
- The --stacktrace option now turns on stack traces instead of quiet mode
- The OpenTelemetry settings are read only once
- Data explorer fixes: the settings gear is drawn (many systems have no font for it), Browse
  buttons name the source when an API offers a dataset twice and old data ages are given in
  months or years, no false warning of missing values with area statistics, meteogram wind
  barbs get a strip of their own, points of a box are not named by the box, the tephigram
  is fitted to the levels drawn, sounding panels share the row, 100 hPa top for sections,
  maps show no empty space beyond 180 degrees, the Browse map fits the regional datasets,
  the comparison choices show the whole producer name
- Data explorer: the error message of the server (problem detail, plugin error header or
  text) and empty results are shown below the request
- Data explorer: a Browse page of the data of all the APIs: one card per dataset with its kind,
  period, themes and parameters, narrowed by a search, kinds, themes and a point on the map, and
  opened in each API offering it with the parameters searched for; a Browse all data button of
  the navigation bar opens it from any API
- Data explorer: Finnish and Swedish besides English (explorer-fi.js, explorer-sv.js, the
  language chosen in the settings menu or by explorer_defaults.language or the browser)
- Data explorer: regional defaults of the server (api_catalog.explorer_defaults: first map
  view, location examples, Coverages projections, clock, units) with neutral built-in defaults;
  a settings menu with the 12/24-hour clock, the units, the language and the licences; times
  entered as text in the chosen clock; temperatures in K and pressures in Pa shown in the
  chosen units (C/F/K, m/s/kt/km/h/mph, hPa/Pa/inHg, m/ft), also on the Coverages maps;
  the last view opens again when the page is opened without one (local storage, no cookies)
- Data explorer: maps of a Coverages request in up to four linked panels (shared view, time and
  point, a parameter, level and colours each), read by the browser from a small GeoTIFF in
  longitude and latitude, with the time series of the point clicked
- Data explorer: one time back or forward on every time slider; a value clicked on the map shows
  the time series of the point (the profile when there is one time), and maps of several levels
  show the level chosen
- Data explorer: soundings side by side in panels sharing their scales, and the values of the
  levels of a sounding as a table that marks the level pointed
- Data explorer: the sensors of the chosen observation stations listed per parameter as buttons
  toggling the sensor numbers, marking the default sensor and sensors whose values ended
- Data explorer: an optional API key, sent as the fmi-apikey header of the requests
- Data explorer: units of temperatures (C, K, F), wind speeds (m/s, kt, km/h) and heights (m, ft)
- Data explorer: the visible view saved as a PNG image (diagrams, charts, legends and the
  analysis of soundings) and the rows as CSV
- Data explorer: the charts of a place compared with another producer, observations or EDR
  collection, with the mean and the mean absolute difference
- Data explorer: meteograms (temperature, precipitation, cloud cover, wind and gusts with
  barbs), of ensembles as the median and the spread of the members
- Data explorer: the analysis of soundings (CAPE, CIN, LFC, EL, lifted index, freezing level,
  K-index, Total totals, precipitable water, 0-6 km shear) and a hodograph
- Data explorer: isotherms, wind barbs and the edge of humid air on cross sections and
  time-height sections
- Data explorer: ensembles with their members stored as levels (leveltype ensemble): the
  members as series, their spread, and the probability of exceeding a threshold
- Data explorer: flights along paths: departure and arrival times, the cross section, the values
  met along the flight and the time series at the times the points are passed
- Data explorer: EDR trajectory queries drawn on the map; paths at their marked points or every
  N km; an animated view of the time series along a path; trajectory CoverageJSON read
- Data explorer: charts of areas with several levels show one level at a time (the lowest by
  default); swarms of thousands of locations are drawn on the canvas and hover in milliseconds;
  charts are drawn when scrolled to
- Data explorer: the hover readouts and guides of diagrams stay under a resting pointer and
  follow the times of an animation
- Data explorer: EDR collections on hybrid sigma-pressure model levels were taken for pressure
  levels, so their soundings were not drawn
- Data explorer: the results open on the chosen view (profile, section, sounding, cross
  section, map) also when the request is run again; the sounding diagram buttons choose it
- Data explorer: animations advance only after the previous time has been drawn, so that a
  slow browser animates more slowly instead of skipping times
- Data explorer: time sliders of profiles, soundings, cross sections and maps animate with a
  play button and a speed choice, and show the available times as ticks
- Data explorer: optional flight levels (ICAO standard atmosphere) on cross sections and
  time-height sections
- Data explorer: TimeSeries paths clicked on the map (e.g. a flight path) with a cross section
  of the levels along the path
- Data explorer: sections use the production isoband colours of the parameter when they cover
  the values, with continuous scales fitted to the data as alternatives
- Data explorer: sounding diagram buttons for level data add the parameters of a sounding,
  run the request and open the chosen diagram
- Data explorer: model levels of grid data are placed by their pressure in Pa (P-PA)
- Data explorer: tephigram and Stüve diagrams next to the skew-T, the sounding of another
  producer for comparison, time-height sections, values under the mouse in all vertical
  diagrams, a top for profiles and sections, and WMO stations of point querydata
- Data explorer skew-T: temperatures named in Kelvins but returned in Celsius (grid T-K) are
  no longer converted twice
- Data explorer: vertical profiles of pressure, model, height and depth levels (value against
  pressure, height, depth or model level, a time slider or all times) and a skew-T log-p
  diagram of soundings with wind barbs and a lifted parcel, in the TimeSeries and EDR modules
- Data explorer charts: locations reporting at different intervals are drawn as lines and their
  percentiles no longer make a comb; parameters without values are named instead of left out
- Data explorer: observation stations operating in the chosen period shown on the map, chosen
  by clicking or by name; EDR results named by the locations of the collection; no "Whole
  data" or "Next 24 h" for observations but "Last week" and "Last month", and a warning of
  long observation periods
- Data explorer: extra columns chosen by group (the data, the location, the station, the time
  and the sun), and for grid producers the details of the data of each parameter (@AT-N model
  run, @L-N level, @FN-N member, @LATLON-N grid point, ...) shown with its series
- Data explorer: producers of the same name from several sources are told apart and
  requested with source; model details for grid producers (model run, geometry, level type,
  levels, ensemble forecast and members) build the parameter keys, with a series per level
  and member; querydata levels are chosen with the levels option
- Data explorer: values over a period (mean, minimum, maximum, sum, median, percentile, ...)
  with the function recommended for each kind of parameter (sums of amounts, circular means
  of directions, warnings for categories), the periods counting the data step right
- Data explorer: observation sensors (a series each), quality code filters and the quality
  codes in the table
- Data explorer at /api/explorer: TimeSeries queries built from the producer metadata with
  parameter and producer autocomplete narrowing each other, default times from the data,
  keyword locations on a map, and uPlot charts (lines per location, or the median and
  percentiles or a swarm of many locations), tables and trees; points, radii and boxes
  chosen on a map narrow the producers to those covering them; the statistics of areas and
  keywords can be computed by the server (needs smartmet-library-timeseries 26.10.17-1 on
  the server for the percentiles); EDR queries (position, radius, area, cube, locations)
  built from the collection metadata, CoverageJSON drawn as charts; Coverages downloads with
  the native grid, the area of the download in the chosen projection and its size before
  downloading; values of grids and stations on a map with a time slider and an editable
  colour scale, by default the production isoband colours of the parameter (the palettes of
  qdless, api_catalog.palette_dir and palette_config); a background map of the
  land, lakes and borders from Natural Earth (public domain) when no tile layer is
  configured; files installed to
  /usr/share/smartmet/explorer, requires smartmet-uplot
- API catalog entries have a kind (x-smartmet-kind), Publisher::addToCatalog() with a kind
- ABI change compared to 26.10.16-2: CatalogEntry, CatalogSettings and Catalog have new
  members, smartmet-plugin-frontend must be rebuilt
- API catalog (RFC 9727): Spine::OpenAPI::Publisher::addToCatalog() lists an API in the
  catalog of the server, served by the reactor at /api, /.well-known/api-catalog and
  /api/docs (Swagger UI with all APIs in a selector) when some plugin has added an API.
  Settings in the api_catalog group of the server configuration. Spine::OpenAPI::Catalog
  and parseCatalog() let the frontend serve the merged catalog of the backends.
  No ABI change: only new functions and classes
- boost_any_to_string: cast char* values as char*
- expandVariables: name the referenced setting in the non-string value error
- ContentHandlerMap::removeContentHandlers: erase an emptied admin request entry after its loop
- Split functions with a cognitive complexity above 25 into smaller helpers, no functional changes
- ABI change: new or changed members in installed headers, dependent packages must be rebuilt

* Fri Oct 16 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.16-1.fmi
- Fixed compiler warnings and clang-tidy findings (unused code, unreachable code, empty statements, member initialization, parameter passing, noexcept), no functional changes
- ABI change: parameters passed by const reference or by value, removed unused members and defaulted copy operations, dependent packages must be rebuilt

* Thu Oct 15 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.15-1.fmi
- Declare member functions and parameters const where nothing is modified (const correctness), no functional changes
- Requires 26.10.15 versions of newbase due to their ABI changes
- Fixed mechanical clang-tidy findings (internal linkage, unused parameters, initialization, redundant code), no functional changes
- Fixed clang-tidy style findings (loops, nested conditionals, dead code)
- Fixed clang-tidy correctness findings (member initialization, rule of five, printf formats, dead stores)
- Implemented Request::headersToString

* Sun Oct 11 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.11-2.fmi
- New private admin request what=packages lists the versions of the packages loaded into the
  running process, read from the ELF notes of the mapped binaries (.note.package and the
  SmartMet note from smartmet-utils 26.10.15) instead of the package database, together with
  the installed version from rpm or dpkg-query, the git commit, the GNU build-id and whether a
  restart is needed because the file was replaced on disk. all=1 lists all libraries.
- smartmet-plugin-test: an expected output file <test>.regex validates environment dependent
  responses with a regular expression (Perl syntax, free-spacing mode) matching the whole result

* Sun Oct 11 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.11-1.fmi
- OPTIONS (CORS preflight) handling, the POST Content-Type check and the rejection of
  unsupported methods no longer depend on access logging being enabled (Mikko Rauhala)
- /robots.txt is served from the file named by the new robots_txt setting, read at startup;
  without the setting nothing is served
- Added Spine::OpenAPI: generated OpenAPI 3.1 definitions and Swagger UI documentation pages
  (<root>/api, <root>/api/docs) for the plugin APIs. Definitions requested with an apikey are
  sent with Cache-Control: private, and the documentation page with a Content-Security-Policy.
  The documentation page shows the executed request as bash, Python, R and JavaScript
  snippets, and as scripts looping over days, weeks, months or years, already while the
  parameters are entered. JSON and XML responses are shown as a collapsible tree, and the
  locations of a keyword on a map (openapi.map_tiles, map_tile_size, map_attribution)
- RoadWW is a data derived parameter (BRAINSTORM-2786)
- Requires smartmet-library-newbase >= 26.10.11 for RoadWW
- HTTP::Message::setHeader replaces control characters in header values with spaces and
  rejects header names which are not RFC 9110 tokens
- Open the plugin/engine readability test file with O_CLOEXEC
- Use auto and return {} where clang-tidy suggests it, no functional changes
- Mark overriding methods override and use nullptr, no functional changes
- Use = default and using declarations where clang-tidy suggests it, no functional changes
- Use emplace and C++ standard library headers where clang-tidy suggests it, no functional changes
- Use raw string literals and std::make_shared where clang-tidy suggests it, no functional changes
- Use range-based for loops where clang-tidy suggests it, no functional changes
- smartmet-plugin-test: an X-Test-Headers request header adds the response status and the
  listed response headers to the compared output

* Sat Oct  3 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.3-2.fmi
- Select the longest matching URI prefix handler, previously a handler for /edr would also have
  handled requests to a nested prefix handler such as /edr/collections

* Sat Oct 03 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.3-1.fmi
- Use boost::regex for the plugin test filter
- Give the plugin test requests a localhost client address
- Accept only local and private networks on unfiltered private handlers
- Find plugin IP filters by section name and plugin name alike
- Move string bodies into HTTP messages instead of copying them
- Check the range of parsed durations
- Do not throw from HandlerView destructor
- Warn about private content handlers without an IP filter
- Log HEAD requests as HEAD in the per-handler access log
- Register authenticated admin requests even without admin credentials

* Fri Oct 02 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.2-1.fmi
- Rebuilt against macgyver 26.10.2 where Fmi::Cache::Cache uses CLOCK eviction instead of LRU.
  CLOCK is faster than LRU since a cache hit only takes a shared lock (ABI change)

* Wed Sep 30 2026 Petteri Hintsanen <petteri.hintsanen@fmi.fi> - 26.9.30-1.fmi
- Added FmiApiKey::shouldReturnApiKey function.

* Tue Sep 29 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.9.29-2.fmi
- Added HTTP::selectContentEncoding() for negotiating the response content coding,
  and HTTP::supportedContentEncodings() / HTTP::wildcardContentEncoding() for the
  codings a SmartMet server can produce.
  Quality values are honoured, so an explicitly refused coding such as
  "zstd;q=0" is no longer selected, and "*" is answered with the caller's
  compatibility choice instead of its preferred coding
- Added HTTP::rankContentEncodings() for callers that need every acceptable
  coding rather than only the best one, such as a cache holding some of the
  variants of a resource
- Added HTTP::contentCodedETag() and HTTP::baseETag() for deriving the
  entity-tag of a content coded variant from the coding independent entity-tag
  the data producer generated, and back (RFC 9110 4.3.4)
- HTTP::ETagFilter matches an If-None-Match entity-tag of a content coded
  variant against the entity-tag of the data only when the request accepts that
  coding, and the tag of the identity representation only when it is
  acceptable. A request without Accept-Encoding accepts only the identity
  representation
- Added HTTP::ETagFilter::matchingETag() and HTTP::notModifiedETag() giving the
  If-None-Match entity-tag that matched, which is the ETag a 304 must carry so
  that a cache holding several variants knows which one to use
- Added the 'compresscodings' setting (Options::contentCodings), a comma
  separated list of the content codings the server offers in preference order.
  Only codings the server can produce are accepted and an unknown name stops the
  server at startup, so a codec can be taken out of use across a cluster without
  a rebuild. The startup report prints the offered codings
- ABI change: HTTP::ETagFilter and Options grew

* Sat Sep 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.9.26-1.fmi
- Security: IPFilter rewritten on parsed addresses; supports CIDR blocks and IPv6 in addition to
  the old 192.168.1-10.* patterns, rejects malformed rules at startup and never matches malformed
  addresses (was an out-of-bounds read and a prefix-match bypass)
- Added IPFilter::fromConfig, IPFilter::parseAddress and IPFilter::resolveClientIP for resolving
  the client IP from X-Forwarded-For via a trusted proxy filter (right-most untrusted hop)
- Security: default the admin IP filter to localhost (now also ::1) whenever neither an IP filter
  nor a password is configured; compare Basic-auth digests case-sensitively and in constant time
- A malformed plugin ip_filters setting now fails plugin loading instead of being reported as
  "No IP filter"

* Thu Sep 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.9.24-1.fmi
- Fixed Thread.h includes

* Wed Sep 23 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.9.23-1.fmi
- Use std::shared_lock instead of boost::shared_lock for speed

* Wed Sep 16 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.9.16-2.fmi
- Added JSON::replaceReferences overload taking parsed substitutions, so that json:/ref: valued settings (e.g. WMS layer variants) can be applied before include expansion

* Wed Sep 16 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.9.16-1.fmi
- Repackaged due to Fmi::Cache::Cache locking changes

* Mon Aug 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.8.24-1.fmi
- FileCache: added stamp() returning the modification time and the size of a file for ETag/hash purposes, and a cached entry is now considered unchanged only if both still match; both values come from a single stat call, so the number of stat calls is unchanged

* Wed Aug 19 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.8.19-1.fmi
- Added ConfigTools parseSize() and lookupSizeSetting() for reading byte size
  settings. The value may be an integer, a libconfig long integer, or a string with
  an optional unit, so 'memory_bytes = 34359738368L' can now be written as
  'memory_bytes = "32G"'. Host specific overrides are honoured

* Tue Aug  4 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.8.4-1.fmi
- Add HTTP keep-alive (persistent connection) support

* Thu Jul 16 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.7.16-1.fmi
- FileCache: tolerate a missing file in modification-time checks by caching a negative result (modification_time 0) instead of throwing, so throttled ETag/hash lookups for optional or in-document (url(#...)) references no longer fail; get() still throws when the file content is actually required
* Tue Jul 14 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.7.14-1.fmi
- FileCache re-checks file modification times at most once per configurable interval (default 10 s) to avoid excessive stat calls

* Fri Jul 10 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.7.10-1.fmi
- Fix strerror_r calls

* Tue Jul  7 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.7.7-1.fmi
- SmartMet::Spine::HTTP::ETagFilter: new class fir If-None-Match and If-Match support

* Tue Jun 30 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.6.30-3.fmi
- Renamed the reverse-DNS pending-lookups limit config key dns.maxinflight to dns.maxqueuesize.

* Tue Jun 30 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.6.30-2.fmi
- The reverse-DNS resolver's max simultaneously-pending (queued + in-flight) lookups is now configurable via dns.maxinflight (default 1000).

* Tue Jun 30 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.6.30-1.fmi
- The client-IP reverse-DNS LRU cache is now included in the server's overall cache-statistics report (getCacheStats / admin cache-statistics) as "Spine::HostInfo::dns_cache".

* Mon Jun 29 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.6.29-1.fmi
- Client-IP reverse-DNS resolution is now fully non-blocking: the request thread only enqueues the IP, background workers resolve and cache it (positive/negative TTL), and getHostName reads the cache only. Expired entries are served stale while a background refresh runs. IPv6 is now resolved. Configured via the "dns" config group (dns.resolve/cachesize/positivettl/negativettl/threads).

* Fri Jun 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.6.26-2.fmi
- Thread naming: the engine initialization task now uses the ld-e-* name too (was "Load engine [name]")

* Fri Jun 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.6.26-1.fmi
- Thread naming: Renamed plugin/engine load and shutdown tasks (ld-p-*, ld-e-*, sd-p-*, sd-e-*) and named the log-cleaner and shutdown-watch threads

* Wed Jun 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.6.24-1.fmi
- Streamed responses now log the correct body size and total
  execution time. Access logging for a streamed/chunked response is
  deferred until the server connection layer has sent the final
  chunk: HandlerView::handle registers a completion handler on the
  Response (HTTP::Response::setStreamCompletionHandler /
  runStreamCompletionHandler), which the server invokes with the
  actual number of body bytes streamed. The logged duration then
  spans handler start to last-chunk-sent, and the size is the real
  total instead of 0. Requires the matching smartmet-server change.
  CPU time is unchanged and unaffected: it is not part of the
  access-log file (it only feeds the admin servicestats metric), so
  for streamed responses it keeps measuring the handler thread as
  before.
- Response::getContentLength() no longer returns the size_t(-1)
  "unknown size" sentinel for streamed responses sent with chunked
  transfer encoding (setContent(streamer) with no declared length).
  It now reports 0 in that case. Previously the sentinel
  (18446744073709551615) was written verbatim as the byte count in
  the access log, corrupting any downstream byte-sum analysis.
  Chunked responses use Transfer-Encoding rather than Content-Length,
  so on-the-wire framing is unaffected. This remains the fallback for
  any streamed response whose completion handler never fires.

* Mon Jun 15 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.6.15-1.fmi
- Repackaged to resolve ABI issues

* Tue Jun  9 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.6.9-1.fmi
- Fixed to use new macgyver API for empty caches

* Mon Apr 27 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.4.27-2.fmi
- Per-handler CPU time tracking. HandlerView::handle now
  brackets each handler invocation with
  clock_gettime(CLOCK_THREAD_CPUTIME_ID, ...) calls in
  addition to the existing wall-clock timing, and
  LoggedRequest carries the resulting per-thread CPU
  duration alongside the wall-clock access duration.
  ?what=servicestats&format=json gains a new column
  AverageCPUMs at the end of every row (and in the totals
  row), letting smartmet-monitor and other clients distinguish
  CPU-bound from wait-bound handlers at a glance.
- LoggedRequest gets a new 11-arg constructor that takes
  cpuDuration as a positional argument, plus a delegating
  10-arg overload preserving the historical signature
  (cpuDuration defaults to zero) so out-of-tree callers
  continue to compile and link without changes.

* Mon Apr 27 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.4.27-1.fmi
- New admin handler ?what=mallocstats. Returns the active
  allocator's machine-readable stats dump as the response body
  (JSON for jemalloc, text for mimalloc). Allocator is detected
  at runtime via dlsym; jemalloc is preferred over mimalloc
  over glibc, falling back to a JSON-shaped error string when
  no supported allocator is found. Optional `opts` query
  parameter is passed verbatim to jemalloc's
  malloc_stats_print (defaults to "J" = JSON; see jemalloc
  docs for the full option set). Used by smartmet-monitor's
  Heap panel to display per-arena fragmentation and
  per-bin size-class distribution without needing
  server-side instrumentation hooks.

* Tue Apr 14 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.4.14-1.fmi
- Added methods for getting SHA256 sums based on content of libconfig settings
- Added method for stoping TcpMultiQuery queries

* Mon Apr 13 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.4.13-1.fmi
- Rewrote SmartMetCache due to macgyver Cache changes
- Add stale-while-revalidate and stale-if-error to server Options
- Add optional OpenTelemetry C++ instrumentation

* Fri Mar 13 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.3.13-1.fmi
- Add admin request waitforready. Replace non standard HTTP statuscodes with standard ones

* Mon Mar  9 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.3.9-1.fmi
- Added method Reactor::getConfig

* Wed Feb  4 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.2.4-1.fmi
- Update to proj-9.7, gdal-3.12, fmt-12

* Thu Jan  8 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.1.8-1.fmi
- Avoid incorrect POPST request content type check

* Fri Dec 12 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.12.12-1.fmi
- ContentHandlerMap: support no-match admin/info quey handler

* Wed Dec 10 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.12.10-1.fmi
- SmartMet::Spine::HTTP improvements (https://github.com/fmidev/smartmet-library-spine/pull/43)

* Wed Nov 19 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.11.19-1.fmi
- Thread interruption related bugfix and flush request log before stopping logging

* Tue Nov 18 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.11.18-1.fmi
- Support request loggin in no-match handler

* Mon Oct 27 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.10.27-1.fmi
- Reactor: use std::shared_ptr<> with SmartMetEngine

* Thu Oct 16 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.10.16-1.fmi
- Add admin requests engineinfo adn plugininfo

* Tue Sep 16 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.9.16-1.fmi
- Reactor: log plugins and engines shutdown and destruction times

* Tue Sep  2 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.9.2-1.fmi
- Update Content-Type handling for POST requests

* Mon Sep  1 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.9.1-1.fmi
- Reimplement plugin POST request support

* Thu Aug 21 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.8.21-2.fmi
- Reactor: add possibility to specify action when shutown lasts for too long

* Wed Aug 20 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.8.20-1.fmi
- Options: remove support of coredump_filter

* Tue May 13 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.5.13-1.fmi
- Fix access to /info requests when restricting access to /info requests using IPFilter (attempt 2)

* Mon May 12 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.5.12-1.fmi
- Fix access to /info requests when restricting access to /info requests using IPFilter

* Mon May  5 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.5.5-1.fmi
- Removed alertscript property which was much less useful than anticipated

* Tue Apr 29 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.4.29-1.fmi
- Table::getNames(): fix check whether there is enough column names

* Wed Apr  9 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.4.9-1.fmi
- Update std::terminate handler to support concurrent use

* Tue Apr  8 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.4.8-1.fmi
- Add std::terminate handler for outputting diagnostic information

* Mon Mar 24 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.3.24-1.fmi
- Fixed typo: servics -> service

* Mon Mar  3 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.3.3-1.fmi
- Do not return failure if admin request registration is ignored due to absence of authentication info

* Tue Feb 18 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.2.18-1.fmi
- Update to gdal-3.10, geos-3.13 and proj-9.5

* Fri Jan 17 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.1.17-1.fmi
- Admin/info request update:
- 2 new methods in ContentHandlerMap (getAdminURI and getInfoURI)
- hide unnecessary information from response of /info?what=list

* Wed Jan 15 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.1.15-1.fmi
- Small admin/info request update

* Tue Jan 14 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.1.14-1.fmi
- Only URLdecode URI for response of lastRequests and activeRequests

* Fri Jan 10 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.1.10-1.fmi
- Admin request update (provides public requests also through info URI)

* Wed Nov 27 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.11.27-1.fmi
- Repackage due to smartmet-library-macgyver changes

* Tue Nov 19 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.11.19-1.fmi
- Fix crash in SerialFormatter

* Fri Nov 15 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.11.15-1.fmi
- Improve error reporting of loading/initialization errors of plugins and errors

* Wed Nov 13 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.11.13-1.fmi
- New method ContentHandlerView::hasHandlerView(const std::string&)

* Mon Nov 11 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.11.11-1.fmi
- Force full stack trace from admin requests

* Fri Nov  8 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.11.8-1.fmi
- Add admin request support. Split Reactor class into base class ContentHandlerMap and derived class Reactor

* Fri Nov  1 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.11.1-1.fmi
- Added SmartMet admin request support

* Tue Oct 15 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.10.15-1.fmi
- Removed landscaped parameters as obsolete

* Fri Oct  4 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.10.4-1.fmi
- smartmet-plugin-test: add command line option --force-stack-trace to expose stack traces otherwise disabled

* Sat Sep 28 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.9.28-1.fmi
- Repackaged due to PostgreSQLConnection ABI change

* Mon Aug 12 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.8.12-1.fmi
- Small error reporting improvements

* Wed Aug  7 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.8.7-1.fmi
- Update to gdal-3.8, geos-3.12, proj-94 and fmt-11

* Tue Jul 30 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.7.30-1.fmi
- HandlerView: improve error reporting

* Mon Jul 22 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.7.22-1.fmi
- Replace BOOST_FOREACH and boost::array

* Fri Jul 12 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.7.12-1.fmi
- Replace many boost library types with C++ standard library ones

* Mon May 27 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.5.27-1.fmi
- Update URI prefix handling

* Tue May 21 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.5.21-1.fmi
- Fixed WSI parameter to be data independent

* Mon May  6 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.5.6-1.fmi
- Use Date library (https://github.com/HowardHinnant/date) instead of boost date_time

* Tue Apr 23 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.4.23-1.fmi
- smartmet-plugin-test improvements

* Fri Apr  5 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.4.5-1.fmi
- Added WIGOS wsi support

* Fri Mar 15 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.3.15-1.fmi
- Fixed a potential sigsegv if environment variables are used in arrays of strings

* Thu Feb  8 2024 Mika Heiskanen <mheiskan@rhel8.dev.fmi.fi> - 24.2.8-1.fmi
- Replace secure_getenv with getenv to make developers life easier when for example accessing $HOME

* Tue Jan 30 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> 24.1.30-1.fmi
- Repackaged due to newbase ABI changes

* Tue Dec  5 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.12.5-1.fmi
- Added thread pool settings for admin plugins

* Fri Oct 20 2023 Andris Pavēnis <andris.pavenis@fmi.fi> 23.10.20-1.fmi
- Value: formating to string update
- smartmet-plugin-test: support compressed expected result files

* Tue Oct 10 2023 Andris Pavēnis <andris.pavenis@fmi.fi> 23.10.10-1.fmi
- Support compressed expected result files in smartmet-plugin-test

* Thu Aug 31 2023 Anssi Reponen <anssi.reponen@fmi.fi> - 23.8.31-1.fmi
- Added/moved translation services into spine

* Mon Aug 28 2023 Andris Pavēnis <andris.pavenis@fmi.fi> 23.8.28-1.fmi
- Add support of CORS preflight requests to SmartMet plugins

* Tue Aug  8 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.8.8-1.fmi
- Fixed cfgvalidate to be executable

* Mon Jul 31 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.7.31-1.fmi
- Added ImageFormatter from TimeSeries-plugin

* Fri Jul 28 2023 Andris Pavēnis <andris.pavenis@fmi.fi> 23.7.28-1.fmi
- Repackage due to bulk ABI changes in macgyver/newbase/spine

* Thu Jul 27 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.7.27-1.fmi
- Fixed getURI to urlencode the parameters properly
- Silenced compiler warnings

* Fri Jul 14 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.7.14-1.fmi
- Moved coredump_filter handling to the main program
- Import cfgvalidate from smartmet-fmitools

* Wed Jul 12 2023 Andris Pavēnis <andris.pavenis@fmi.fi> 23.7.12-1.fmi
- Use postgresql 15, gdal 3.5, geos 3.11 and proj-9.0

* Wed Jun 21 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.6.21-1.fmi
- Added a method for substituting JSON values based on qid identifiers needed by the SmartMet WMS-plugin

* Tue Jun 13 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.6.13-1.fmi
- Added ConfigTools::expandvariables to assign internal and getenv variables and changed ConfigBase to use it

* Tue Jun  6 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.6.6-1.fmi
- Added CsvFormatter with missingtext option

* Thu Apr 27 2023 Andris Pavēnis <andris.pavenis@fmi.fi> 23.4.27-1.fmi
- Repackage due to macgyver ABI changes (AsyncTask, AsyncTaskGroup)

* Tue Mar 14 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.3.14-2.fmi
- Improved logging during a shutdown

* Tue Mar 14 2023 Anssi Reponen <mika.heiskanen@fmi.fi> - 23.3.14-1.fmi
- Added kFmiCloudCeilingHFT into data derived parameters (BRAINSTORM-2556)

* Tue Mar  7 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.3.7-1.fmi
- Improved access log filenames

* Mon Feb 27 2023 Andris Pavēnis <andris.pavenis@fmi.fi> 23.2.27-2.fmi
- Reactor: prevent new PostgreSQL connections (and reconnecting) when shutting down (iteration 2)

* Mon Feb 27 2023 Andris Pavēnis <andris.pavenis@fmi.fi> 23.2.27-1.fmi
- Reactor: prevent new PostgreSQL connections (and reconnecting) when shutting down

* Wed Feb 22 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.2.22-1.fmi
- Fix load balancing: fixed frontend to drop the active backend counter if the backend has stopped responding

* Wed Feb  8 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.2.8-1.fmi
- Added HostInfo::getHostName for resolving IPs to host names

* Wed Feb 1 2023 Anssi Reponen <anssi.reponen@fmi.fi> - 23.2.1-1.fmi
- Added language support for station names (BRAINSTORM-2514)

* Mon Jan 16 2023 Andris Pavēnis <andris.pavenis@fmi.fi> 23.1.16-1.fmi
- TcpMultiQuery: fix timeout handling

* Thu Jan 12 2023 Andris Pavēnis <andris.pavenis@fmi.fi> 23.1.12-1.fmi
- Add class TcpMultiQuery for executing several simple TCP queries in paralell

* Fri Dec  2 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.12.2-1.fmi
- SmartMetPlugin: added method for checking permitted request types and for OPTIONS support

* Thu Dec  1 2022 Andris Pavenis <andris.pavenis@fmi.fi> 22.12.1-1.fmi
- Reactor: support of conditional pass of HTTP OPTIONS request to plugins

* Fri Nov 25 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.11.25-2.fmi
- Added Reactor::isEncrypted()

* Fri Nov 25 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.11.25-1.fmi
- HTTP: Add initial OPTIONS request support

* Thu Nov 24 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.11.24-1.fmi
- Fixed active request counting for frontends

* Wed Oct 26 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.10.26-1.fmi
- Added apikey logging

* Mon Sep  5 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.9.5-1.fmi
- Reactor: add method isURIPrefix(const std::string&) const

* Thu Aug 25 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.8.25-1.fmi
- Added a generic exception handler

* Tue Aug 23 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.8.23-1.fmi
- Update due to Fmi::Exception changes

* Fri Aug 19 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.8.19-1.fmi
- Max thread count can now be a percentage instead of a fixed number

* Wed Aug 17 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.8.17-1.fmi
- Fixed BoundingBox::parse_string to handle optional AUTO2 spatial references which contain commas

* Mon Aug  8 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.8.8-1.fmi
- Added configuration setting and command line option for coredump_filter

* Fri Aug  5 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.8.5-1.fmi
- Reactor shutdown fixes. Always show messages about first encountered init task failure

* Fri Jul 29 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.7.29-1.fmi
- Improve reactor shutdown support

* Thu Jul 28 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.7.28-1.fmi
- Reactor: improve shudown handling

* Wed Jul 27 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.7.27-1.fmi
- Repackaged since macgyver CacheStats ABI changed

* Fri Jul 22 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.7.22-1.fmi
- Reactor::shutdown(): ensure that all init tasks have ended before destroying engine and plugin objects

* Wed Jul 20 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.7.20-2.fmi
- Reactor: engine ja plugin loading update

* Wed Jul 20 2022 Andris Pavenis <andris.pavenis@fmi.fi> 22.7.20-1.fmi
- Reactor: improve init task failure handling and shutdown procedure

* Thu Jun 16 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.6.16-1.fmi
- Add support of HEL9, upgrade to libpqxx-7.7.0 (rhel8+) and fmt-8.1.1

* Wed Jun  8 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.6.8-1.fmi
- Added support for WGS84 mode to smartmet-plugin-test

* Tue May 24 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.5.24-1.fmi
- Repackaged due to NFmiArea ABI changes

* Mon May 16 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.5.16-1.fmi
- Add HTTPS support

* Tue May 10 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.5.10-1.fmi
- Avoid unnecessary error messages from dying threads by flagging shutdown before exit

* Fri Apr 29 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.4.29-1.fmi
- ConfigBase: fix incorrect ues of class member instead of parameter

* Tue Apr 26 2022 Andris Pavenis <andris.pavenis@fmi.fi> 22.4.26-1.fmi
- Support handling query URLS beggining with specified string

* Fri Mar 18 2022 Andris Pavenis <andris.pavenis@fmi.fi> 22.3.18-1.fmi
- Move part of code to smartmet-library-timeseries

* Tue Mar 8 2022 Anssi Reponen <anssi.reponen@fmi.fi> - 22.3.8-1.fmi
- Timeseries-related code moved to timeseries-library (BRAINSTORM-2259)

* Thu Feb 10 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.2.10-1.fmi
- Improved error messages on engine/plugin init failure

* Fri Jan 21 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.1.21-1.fmi
- Repackage due to upgrade of packages from PGDG repo: gdal-3.4, geos-3.10, proj-8.2

* Wed Jan 5 2022 Anssi Reponen <anssi.reponen@fmi.fi> - 22.1.5-1.fmi
- Added plugin name as getLoggedRequests() function parameter (BRAINSTORM-2034)

* Tue Dec  7 2021 Andris Pavēnis <andris.pavenis@fmi.fi> 21.12.7-1.fmi
- Update to postgresql 13 and gdal 3.3

* Tue Nov 23 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.11.23-1.fmi
- Added support for x and y query parameters (BRAINSTORM-2091)

* Tue Nov 23 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.11.23-1.fmi
- Added support for x and y query parameters (BRAINSTORM-2091)

* Wed Nov 10 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.11.10-1.fmi
- Use double-conversion library in ValueFormatter (BRAINSTORM-2166)

* Wed Nov 3 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.11.3-1.fmi
- Fixed search order of file-path starting with '/' (BRAINSTORM-2193)

* Mon Oct 18 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.10.18-1.fmi
- Use resources directory for common resources (BRAINSTORM-2164)

* Tue Oct 12 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.10.12-1.fmi
- DEM-parameter added to location parameters (BRAINSTORM-2169)

* Mon Oct 11 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.10.11-1.fmi
- New time aggregation function added

* Fri Sep 17 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.9.17-1.fmi
- Repackaged to resolve CircleCI issues. Updated RPM dependencies.

* Mon Sep 13 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.9.13-1.fmi
- Repackaged due to Fmi::Cache statistics fixes

* Fri Sep 10 2021 Andris Pavēnis <andris.pavenis@fmi.fi> 21.9.10-1.fmi
- Plugin tests now detect WGS84 branch mode
- Move smartmet-plugin-test to a separate RPM package

* Tue Sep  7 2021 Andris Pavēnis <andris.pavenis@fmi.fi> 21.9.7-1.fmi
- Use libconfig17 ja libconfig17-devel

* Mon Aug 30 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.8.30-1.fmi
- Cache counters added (BRAINSTORM-1005)

* Sat Aug 21 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.8.21-1.fmi
- Faster LocalTimePool with unordered_map instead of map

* Fri Aug 20 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.8.20-1.fmi
- Faster TableFormatter code

* Thu Aug 19 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.8.19-1.fmi
- Start using local time pool to avoid unnecessary allocations of local_date_time objects (BRAINSTORM-2122)

* Tue Aug 17 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.8.17-1.fmi
- Simplified shutdown mechanism

* Wed Jul 28 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.7.28-1.fmi
- Silenced several compiler warnings
- Initialize locations to NaN coordinates by default

* Mon Jul  5 2021 Andris Pavēnis <andris.pavenis@fmi.fi> 21.7.5-1.fmi
- Move DataFilter from obsengine to spine

* Tue Jun 22 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.6.22-1.fmi
- Merged WGS84 branch to master

* Tue Jun 15 2021 Andris Pavēnis <andris.pavenis@fmi.fi> 21.6.15-1.fmi
- Avoid thread interruption in destructors

* Mon May 31 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.5.31-1.fmi
- Deprecated Hash.h, use macgyver library Hash.h instead

* Fri May 21 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.5.21-1.fmi
- Fixed TimeSeriesGeneratorOptions hash_value generation

* Thu May 20 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.5.20-3.fmi
- Repackaged with improved hashing functions

* Thu May 20 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.5.20-2.fmi
- Added Parameter::hashValue()

* Thu May 20 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.5.20-1.fmi
- Use Fmi hash functions, boost::hash_combine produces too many collisions

* Wed May 19 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.5.19-1.fmi
- Added Reactor::isInitializing() to be used by the backend plugin

* Tue May 11 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.5.11-1.fmi
- Changed meaning of precision -1 in ValueFormatter to mean shortest possible presentation by {fmt}

* Fri Apr 16 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.4.16-1.fmi
- Handle errors when running the configured alert script

* Thu Apr 15 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.4.15-1.fmi
- Fixed active requests log cleaning code to handle exceptions

* Sat Mar 27 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.3.27-1.fmi
- Fixed alert print of active requests to count rows correctly

* Tue Mar  9 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.3.9-1.fmi
- Print active requests when the alert script is triggered if verbose mode is on

* Mon Mar  1 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.3.1-1.fmi
- Prefer emplace_back over push_back for speed

* Sat Feb 27 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.2.27-1.fmi
- Added support for metaparameter enumerations

* Fri Feb  5 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.2.5-1.fmi
- Improved padding of PluginTest output for clarity

* Fri Jan 29 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.1.29-1.fmi
- Always run test scripts by default if the script exists

* Thu Jan 14 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.1.14-1.fmi
- Repackaged smartmet to resolve debuginfo issues

* Tue Jan  5 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.1.5-2.fmi
- Upgrade to fmt 7.1.3

* Tue Jan  5 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.1.5-1.fmi
- Repackaged due to geos39 upgrade

* Wed Dec 30 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.12.30-3.fmi
- Install /usr/bin/smartmet-plugin-test with smartmet-library-spine instead of separate RPM

* Wed Dec 30 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.12.30-2.fmi
- Move smartmet-plugin-test to a separate RPM package (smartmet-plugin-test)
- Fix dependency problem from previous version 20.12.30-1.fmi

* Wed Dec 30 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.12.30-1.fmi
- Rebuild due to jsoncpp upgrade for RHEL7 (also RHEL8 to avoid broken RPM dependencies)

* Tue Dec 15 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.12.15-1.fmi
- Upgrade to pgdg12

* Thu Dec 10 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.12.10-1.fmi
- Adapt to changes in makefile.inc

* Fri Dec  4 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.12.4-3.fmi
- Import PluginTest from WFS plugin, modify for use with all plugins
- install as part of smartmet-library-spine-devel package

* Fri Dec  4 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.12.4-2.fmi
- PluginTest.h updates (support comments in ignore list, warn about ignores not found)

* Thu Dec  3 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.12.3-1.fmi
- Additional manual cleanup in Reactor destructor

* Mon Nov 23 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.11.23-1.fmi
- Small PluginTest.h update (supports specifying ignore lists)

* Wed Oct 28 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.10.28-2.fmi
- Rebuild due to fmt upgrade

* Wed Oct 28 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.10.28-1.fmi
- Optimized JsonCache for speed

* Mon Oct 26 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.10.26-1.fmi
- Enabled .testignore files in plugin tests

* Tue Oct 20 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.10.20-1.fmi
- Rebuild to API incompatible libconfig replacement (libconfig update to 1.7.2)

* Thu Oct 15 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.10.15-1.fmi
- libmft internal alignment has been deprecated, use zero fill automatically instead

* Wed Oct 14 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.10.14-1.fmi
- Do not use stringstreams in TableFormatter API due to GNU std::locale locks

* Fri Oct  9 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.10.9-1.fmi
- Use Fmi::trim for speed

* Thu Oct  8 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.10.8-1.fmi
- Fix SmartMetPlugin::initPlugin (cleanup in case of C++ exception)

* Wed Oct  7 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.10.7-3.fmi
- Added throttle.alert_limit for controlling when to run the alert script

* Wed Oct  7 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.10.7-2.fmi
- Prevent unnecessary coredump if engine shutdown hooks throw during the shutdown

* Wed Oct  7 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.10.7-1.fmi
- Rebuilt due to smartmet-library-macgyver makefile.inc changes
- Fail build if libsmartmet-spine.so has unresolved external references

* Tue Oct  6 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.10.6-1.fmi
- Enable include paths relative to main configuration file

* Mon Oct  5 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.10.5-1.fmi
- Use makefile.inc from smartmet-library-macgyver

* Wed Sep 23 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.9.23-1.fmi
- Removed Spine::Exception, using Fmi::Exception instead
- Made Value destructor non-virtual

* Mon Sep 14 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.9.14-3.fmi
- Removed obsolete warning messages on log cleaning

* Mon Sep 14 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.9.14-2.fmi
- Do not run the alert system command when ramping up to full throttle

* Mon Sep 14 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.9.14-1.fmi
- Added possibility to run an alert system command when active requests limit is broken

* Tue Sep  8 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.9.8-1.fmi
- Reactor shutdown support update

* Fri Sep  4 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.9.4-1.fmi
- Forward declare GDAL classes in CRSRegistry header to avoid dependency escalation

* Tue Sep  1 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.9.1-1.fmi
- PluginTest now calls Reactor::init as required by the new API

* Wed Aug 26 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.08.26-1.fmi
- Use std::unique_ptr<Fmi::AsyncTaskGroup> in Reactor class
- Move loading engines and plugins to init() method
- Reactor: stop other async init tasks if one or more failed

* Tue Aug 25 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.08.25-1.fmi
- Use Fmi::AsyncTaskGroup in Reactor class

* Fri Aug 21 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.8.21-1.fmi
- Upgrade to fmt 6.2

* Tue Aug 11 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.8.11-2.fmi
- Throttling is now lowered only by 200 OK responses

* Tue Aug 11 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.8.11-1.fmi
- Improved throttling messages
- Fixed command line parsing of throttling restart_limit

* Mon Aug 10 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.8.10-1.fmi
- Added throttling for slowing down the server during high load

* Fri Jul 31 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.7.31-1.fmi
- Repackaged due to libpqxx upgrade

* Tue Jul 28 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.6.28-2.fmi
- Log also response size and ETag (or "-" if not set)

* Tue Jul 28 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.6.28-1.fmi
- Exceptions now print nothing if stack traces are disabled

* Mon Jun  8 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.6.8-1.fmi
- Upgraded libpqxx

* Wed May 27 2020 Anssi Reponen <anssi.reponen@fmi.fi> - 20.5.27-1.fmi
- Fixed bug in parameter parsing when square brackets are present
- For example 'percentage_t[0:60](TotalCloudCover)'

* Tue May 26 2020 Anssi Reponen <anssi.reponen@fmi.fi> - 20.5.26-1.fmi
- Accept altenative interval separators in time-aggragation functions (BRAINSTORM-1828)
- In addition to ':'-character also '/'- and ';'-characters are supported

* Tue May 12 2020 Anssi Reponen <anssi.reponen@fmi.fi> - 20.5.12-1.fmi
- Ported to use GDAL 3.0
- Support for sensors, TaggedFMISIDs (BRAINSTORM-1678)

* Thu May  7 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.5.7-1.fmi
- Import CRSRegistry from GIS engine

* Tue May  5 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.5.5-1.fmi
- Do not print a stack trace for errorneous time strings given by the user

* Sat Apr 18 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.4.18-1.fmi
- Upgrade to Boost 1.69

* Mon Apr  6 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.4.6-1.fmi
- New template method Reactor::getEngine

* Mon Mar  9 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.3.9-1.fmi
- Update ParameterTools.(cpp|h): add missing import of is_time_parameter()

* Thu Mar  5 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.3.5-1.fmi
- Import ParameterTools.(cpp|h) from timeseries plugin
- Import special parameter handling part from obsengine

* Wed Feb 26 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.2.26-1.fmi
- Improved messages on plugin registration
- Fixed verbose mode output alignment

* Thu Feb 13 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.2.13-1.fmi
- Added support for private request handlers which frontends are not informed about

* Tue Feb 11 2020 Anssi Reponen <anssi.reponen@fmi.fi> - 20.2.11-1.fmi
- Aggregation function must not fail if aggregation vector contains only Spine::TimeSeries::None() objects (BRAINSTORM-1756)

* Mon Feb 10 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.2.10-1.fmi
- Import class MultiLanguageString from WFS plugin
- Import class MultiLanguageStringArray from WFS plugin

* Fri Feb  7 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.2.7-1.fmi
- Initialize Station POD members to zero to avoid random station numbers etc

* Wed Feb 5 2020 Anssi Reponen <anssi.reponen@fmi.fi> - 20.2.5-1.fmi
- Interpolate- and nearest-functions added (BRAINSTORM-1504)
- Aggregation-related bugs fixed (BRAINSTORM-1755)

* Wed Jan 15 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.1.15-1.fmi
- Added active request throttling

* Fri Dec 13 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.12.13-1.fmi
- Removed obsolete GDAL dependency

* Tue Dec 10 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.12.10-1.fmi
- Upgrade to gdal30

* Wed Dec  4 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.12.4-1.fmi
- Fixed dependency to be on gdal-libs instead of gdal

* Wed Nov 20 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.11.20-2.fmi
- Bind tests to port 0, since any available port will do. This enables parallel plugin tests.

* Wed Nov 20 2019 Anssi Reponen <anssi.reponen@fmi.fi> - 19.11.20-1.fmi
- New data member added in Parameter class (original case sensitive name). Bugfix: don't try to parse nonexistent parameter functions (BRAINSTORM-1726)

* Thu Oct 31 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.10.31-1.fmi
- Rebuilt due to newbase API/ABI changes

* Tue Oct 29 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.10.29-1.fmi
- Plugin tests are now run by a class with multiple controllable settings

* Tue Oct  8 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.10.8-1.fmi
- Fixed dependency to be mariadb-libs instead of mariadb-embedded

* Tue Oct  1 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.10.1-1.fmi
- Added option --stacktrace to enable a stack trace printout on crashes (default is from now on is false)

* Fri Sep 27 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.9.27-1.fmi
- Fixed PluginTest to print diff results after the actual tests, parallel runs made output overlap

* Thu Sep 26 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.9.26-1.fmi
- Use std::string and fmt::format in Exception instead of std::ostringstream to avoid locks
- Added ASAN and TSAN builds
- Removed support for RHEL6
- Added object.c_str() calls needed for RHEL8
- Use Fmi::to_simple_string instead of Boost version to avoid locale locks (TSAN)
- Use Fmi::looks_signed_int instead of regexes to avoid locale locks (TSAN)
- SmartMet Server plugin tests can now be run in parallel for the benefit of TSAN
- Use atomics when logging (TSAN)
- Reactor now uses atomic status variables (TSAN)
- Use std::shared_ptr instead of pointer in SmartMet::Spine::Exception for linking to previous exception
- Configuration entry redirect support in SmartMet::Spine::ConfigBase

* Tue Sep 17 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.9.17-1.fmi
- Fixed ActiveBackends class to destroy gracefully by moving its mutex into the cpp file

* Wed Aug 28 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.8.28-1.fmi
- Added optional fmisid information to Location objects

* Wed Aug 14 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.8.14-1.fmi
- Rewrote log requests to avoid large copies and thread exhaustion

* Wed Aug  7 2019 Andris Pavenis <andris.pavenis@fmi.fi> - 19.8.7-1.fmi
- SmartMet::Spine::Exception: exception handling improvement

* Fri Aug  2 2019 Andris Pavenis <andris.pavenis@fmi.fi> - 19.8.2-1.fmi
- SmartMet::Spine::Exception: only look for exception type when there is any

* Fri Jun 28 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.6.28-1.fmi
- Fixed WxmlFormatter to skip origin times which do not look like ISO timestamps

* Tue Jun  4 2019 Andris Pavenis <andris.pavenis@fmi.fi> - 19.6.4-1.fmi
- SmartMet::Spine::HTTP::Authentification: logging improvements

* Wed May  8 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.5.8-1.fmi
- Json::expand case insensitivity now applies to the qid too, not just the querystring parameters

* Tue May  7 2019 Andris Pavenis <andris.pavenis@fmi.fi> - 19.5.7-1.fmi
- SmartMet::Spine::HTTP::Authentification: new methods clearUsers and removeUser

* Mon Apr 29 2019 Anssi Reponen <anssi.reponen@fmi.fi> - 19.4.29-1.fmi
- Fixed bug in filtering: filter data even if there is no aggregation invloved

* Thu Apr 25 2019 Andris Pavenis <andris.pavenis@fmi.fi> - 19.4.25-1.fmi
- Fixed typos in method names in SmartMet::Spine::HTTP::Authentification

* Tue Apr 23 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.4.23-1.fmi
- Filter data in aggregation functions (BRAINSTORM-1546)

* Fri Apr 12 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.4.12-1.fmi
- Added generic HTTP authentication class

* Thu Apr  4 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.4.4-1.fmi
- Added possibility to remove content handlers

* Thu Mar 14 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.3.14-1.fmi
- Fixed RadarPrecipitation1h name conversion

* Thu Feb 28 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.2.28-1.fmi
- ActiveRequests object now stores the entire request for improved reports

* Thu Dec 13 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.12.13-2.fmi
- Improved error reporting if host specific configpath file is not found

* Thu Dec 13 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.12.13-1.fmi
- Improved error reporting when stack traces have been disabled

* Tue Dec  4 2018 Pertti Kinnia <pertti.kinnia@fmi.fi> - 18.12.4-1.fmi
- Added paging to Table (BS-1430)

* Tue Nov 27 2018 Heikki Pernu <heinkki.pernu@fmi.fi> - 18.11.27-1.fmi
- Set PluginTest.h directory list ordering to alphabetical

* Fri Nov 23 2018 Heikki Pernu <heikki.pernu@fmi.fi> - 18.11.23-1.fmi
- Added boost-devel to devel package requirements due to needed headers

* Fri Nov  9 2018 Anssi Reponen <anssi.reponen@fmi.fi> - 18.11.9-1.fmi
- Support for data_source-field added (BRAINSTORM-1233)

* Mon Nov  5 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.11.5-1.fmi
- Added tracking of the number active requests to backends to enable faster load balancing

* Sun Nov  4 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.11.4-1.fmi
- Added handling of shutdown (3210) and high_load (4321) response codes

* Fri Oct 26 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.10.26-3.fmi
- Use portable BOOST_CURRENT_FUNCTION instead of gcc METHOD_NAME

* Fri Oct 26 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.10.26-2.fmi
- configfile settings can now be overridden in the overrides-section

* Fri Oct 26 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.10.26-1.fmi
- Check for shutdown requests more often

* Thu Oct 11 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.11.1-1.fmi
- Improved error messages for configuration file errors

* Sat Sep 29 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.9.29-1.fmi
- Upgraded to latest fmt

* Mon Sep 24 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.9.24-1.fmi
- Removed an extra std::move

* Sun Sep 23 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.9.23-1.fmi
- Silenced CodeChecker warnings

* Thu Sep 13 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.9.13-1.fmi
- Options::report now prints the OOM handler

* Wed Sep 12 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.9.12-1.fmi
- Added new_handler to Options

* Tue Sep 11 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.9.11-2.fmi
- Silenced several CodeChecker warnings

* Tue Sep 11 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.9.11-1.fmi
- Added parameter 'weathernumber' to ParameterFactory

* Wed Sep 5 2018 Anssi Reponen <anssi.reponen@fmi.fi> - 18.9.5-1.fmi
- Count-function supports now also string fields (BRAINSTORM-1131)

* Thu Aug 30 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.8.30-2.fmi
- Silenced CodeChecker warnings

* Thu Aug 30 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.8.30-1.fmi
- Options now checks there are no positional arguments

* Mon Aug 20 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.8.20-1.fmi
- Added optional_size and required_size, optional_unsigned_int and required_unsigned_int should be avoided

* Wed Aug 15 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.8.15-1.fmi
- Try to avoid reallocations while building request strings

* Mon Aug 13 2018 Anssi Reponen <anssi.reponen@fmi.fi> - 18.8.13-1.fmi
- Support for 'wkt' parameter added
- Fixed formatting of LonLat-data in OStreamVisitor

* Thu Aug  9 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.8.9-1.fmi
- Silenced more CodeChecker warnings

* Tue Aug  7 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.8.7-1.fmi
- Silenced several CodeChecker warnings

* Fri Aug  3 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.8.3-1.fmi
- Cast __PRETTY_FUNCTION__ to char * to avoid code analysis warnings

* Thu Aug  2 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.8.2-2.fmi
- Fixed ValueFormatter to handle unknown floatfield values

* Thu Aug  2 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.8.2-1.fmi
- Added default values for Point and BoundingBox double fields

* Wed Aug  1 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.8.1-1.fmi
- Use C++11 for-loops instead of BOOST_FOREACH

* Thu Jul 26 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.7.26-1.fmi
- Added JsonCache to store parsed JSON files with a modification time check

* Mon Jul 23 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.7.23-2.fmi
- Silenced CodeChecker warnings
- Fixed accumulation initial value to be double instead of int

* Mon Jul 23 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.7.23-1.fmi
- Use libfmt instead of string streams in ValueFormatter to avoid global locale locks

* Wed Jul  4 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.7.4-1.fmi
- Avoid using ostringstream in HTTP code to avoid global locale locks

* Mon Jun 18 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.6.18-1.fmi
- Fixed shutdown message not to be Frontend specific

* Wed Jun  6 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.6.6-1.fmi
- Added configpath setting which enables easy host name specific names for config files

* Sun May 27 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.27-1.fmi
- Added request start time to default file logs

* Wed May 23 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.23-1.fmi
- format=debug and format=html now escape special HTML characters

* Mon May 21 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.21-1.fmi
- Fixed slow pool max requeue size initialization from command line

* Tue May 15 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.15-1.fmi
- Added option --maxrequestsize with default value 131072 (the previously hard coded value)

* Mon May 14 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.14-2.fmi
- Fixed --maxactiverequests not to have alias -q which is already in use

* Mon May 14 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.14-1.fmi
- Added possibility to limit the number of active requests

* Fri May 11 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.11-1.fmi
- Create access log directory if it does not exist already

* Wed May  9 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.9-2.fmi
- Frontends now log active requests

* Wed May  9 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.9-1.fmi
- Added class ActiveRequests

* Fri May  4 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.4-1.fmi
- Changed latitude and longitude to be data derived variables

* Wed May  2 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.2-1.fmi
- Repackaged since newbase NFmiEnumConverter ABI changed

* Wed Apr 11 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.4.11-1.fmi
- Assign a known parameter number to meta parameters too if possible (WindUMS and WindVMS)

* Tue Apr 10 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.4.10-1.fmi
- WindUMS and WindVMS are now meta parametrs to enable rotation away from grid orientation

* Sat Apr  7 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.4.7-2.fmi
- Upgrade to boost 1.66

* Sat Apr  7 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.4.7-1.fmi
- Added base64 decoding

* Mon Mar 26 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.3.26-1.fmi
- Store request start time in SmartMetPlugin::callRequestHandler to ease debugging

* Thu Mar 22 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.3.22-1.fmi
- Added parameter GridNorth to ParameterFactory

* Wed Mar 21 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.3.21-1.fmi
- SmartMetCache no longer tries to initialize FileCache if its size is set to zero

* Wed Mar  7 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.3.7-1.fmi
- Improved error message for invalid configuration files parsed by class Options

* Tue Feb 27 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.2.27-1.fmi
- Meta parameters names are now case independent

* Mon Feb 26 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.2.26-1.fmi
- Added timestamps to engine and plugin initialization messages

* Thu Feb 22 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.2.22-1.fmi
- Symbol and SymbolText changed to SmartSymbol and SmartSymbolText

* Wed Feb 14 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.2.14-1.fmi
- Added data derived parameters 'symbol' and 'symboltext'
- Cleaned up exception handling

* Fri Feb  9 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.2.9-1.fmi
- SmartMetEngine now has a reactor datamember to provide reactor services to engines

* Mon Jan 15 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.1.15-2.fmi
- Automatically trim parameter definitions to avoid trivial user errors

* Mon Jan 15 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.1.15-1.fmi
- Recompiled with latest postgresql and libpqxx

* Thu Nov 30 2017 Anssi Reponen <anssi.reponen@fmi.fi> - 17.11.30-1.fmi
- PostGISDataSource class removed (BRAINSTORM-722)

* Wed Nov 22 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.11.23-1.fmi
- Improved progress reports on engine and plugin initialization

* Mon Nov 13 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.11.13-1.fmi
- Fixed resolving of relative paths in the main configuration file

* Fri Nov 10 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.11.10-1.fmi
- Added host dependent configuration setting lookup

* Thu Nov  2 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.11.2-1.fmi
- Added reporting on when all plugins or engines have been initialized

* Wed Nov  1 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.11.1-1.fmi
- Rebuilt due to GIS-library API change

* Mon Oct 23 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.10.23-1.fmi
- Added timestamps to error logging

* Wed Oct 18 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.10.18-1.fmi
- Added error checking for missing/unreadable configuration files

* Thu Oct 12 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.10.12-1.fmi
- Fixed ConfigBase to allow paths to be relative to files in current directory

* Wed Sep 13 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.9.13-1.fmi
- Added Exception::Trace as a simpler way to trace exceptions

* Fri Sep  8 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.9.8-1.fmi
- Fixed Json expansion to insert missing objects along the variable path

* Mon Aug 28 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.8.28-1.fmi
- Upgrade to boost 1.65
- Exception::disable -methods now return the exception itself to enable command chaining

* Sun Aug 20 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.8.20-1.fmi
- Removed throwing from ~DynamicPlugin for causing std::terminate

* Thu Aug  3 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.8.3-1.fmi
- Added HTTP::urlencode and HTTP::urldecode

* Mon Jul 10 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.7.10-1.fmi
- Print stack trace if PluginTest fails to run

* Wed May 31 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.5.31-1.fmi
- Added a separate method for substituting JSON references from query strings

* Fri May  5 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.5.5-1.fmi
- Added HTTP method getProtocol for getting protocol from header

* Thu Apr 27 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.4.27-1.fmi
- Allow empty paths in get_optional_path

* Wed Apr 26 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.4.26-1.fmi
- Added ConfigBase::get_mandatory_path_array method

* Mon Apr 10 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.4.10-1.fmi
- Added ConfigBase methods get_optional_path and get_mandatory_path
- Modified code to allow relative paths for libfile and configfile

* Sat Apr  8 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.4.8-2.fmi
- Exception::addParameter, addDetail and addDetails now return this to enable chaining

* Sat Apr  8 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.4.8-1.fmi
- Added Exception::printError to simplify printing error messages with time stamps, stack traces etc

* Thu Mar 16 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.3.16-1.fmi
- Fixed JsonFormatter to escape the characters required by the RFC

* Wed Mar 15 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.3.15-1.fmi
- Added logging and stack trace modes to Exception class

* Tue Mar 14 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.3.14-1.fmi
- Switched to use macgyver StringConversion tools 

* Mon Mar 13 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.3.13-1.fmi
- Recompiled with latest newbase and macgyver

* Fri Feb  3 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.2.3-1.fmi
- Fixed plugin base to flush error messages before exit

* Wed Feb  1 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.2.1-1.fmi
- FmiApiKey implementation refactored

* Tue Jan 24 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.1.24-1.fmi
- Added flushing of stdout to make sure the stack trace is printed if an engine is terminated

* Fri Jan 13 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.1.12-1.fmi
- Improved debug-mode html output
- Valid html5 output in debug-mode

* Tue Jan 10 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.1.10-1.fmi
- Added header FmiApiKey.h (function FmiApiKey::getFmiApiKey()) for extracting request apikey

* Wed Jan  4 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.1.4-1.fmi
- Updated newbase and macgyver dependencies

* Wed Nov 30 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.11.30-1.fmi
- Added stack trace print if init() fails

* Tue Nov 29 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.11.29-1.fmi
- Fixed the default crs value of BoundingBox.

* Tue Nov  1 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.11.1-1.fmi
- Namespace changed.
- Derive Exception from std::exception

* Thu Sep 29 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.9.29-1.fmi
- HandlerView no longer rethrows exceptions, only an error is printed

* Tue Sep  6 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.9.6-1.fmi
- Added a new exeception handling mechanism. The idea is that the methods
- cannot let any exception passing through without a control. So, the methods
- must catch all exception and most of the cases they just throw their own
- "BrainStorm::Exception" instead. In this way get an exception hierarchy that works 
- like a stack trace. Notice that it is very easy to add additional details and
- parameters related to the exception when using BrainStorm::Exception class.

* Tue Aug 30 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.8.30-1.fmi
- Made response counters atomic

* Tue Aug 23 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.8.23-1.fmi
- Added a new response code for shutdown (3210), using instead of 503 from now on

* Mon Aug 15 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.8.15-1.fmi
- The init(),shutdown() and requestHandler() methods are now protected methods
- in the BrainStormPlugin class. These methods are called from the public methods
- of the same class. This gives us better overall control what comes to the init,
- the shutdown and the request handling.
- Fixed a potential segmentation fault from using an unopened log file

* Tue Jun 14 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.6.14-1.fmi
- Full recompile due to newbase API changes

* Thu Jun  2 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.6.2-1.fmi
- Full recompile

* Wed Jun  1 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.6.1-1.fmi
- Added graceful server shutdown

* Mon May 16 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.5.16-1.fmi
- Use TimeZones instead of TimeZoneFactory

* Wed Apr 20 2016 Tuomo Lauri <tuomo.lauri@fmi.fi> - 16.4.20-1.fmi
- Added possibility for plugin lazy linking
- Timeseries generator now handles climatological data tools

* Tue Apr 12 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.4.12-1.fmi
- Fixed rounding in scientific mode

* Fri Mar  4 2016 Tuomo Lauri <tuomo.lauri@fmi.fi> - 16.3.4-1.fmi
- Checking correct rounding of double precision values that last digit is 5.

* Mon Feb 22 2016  Santeri Oksman <oksman@dev.dev.weatherproof.fi> - 16.2.22-1.fmi
- Fixes to timestep handling
- Add method all() which can be used to determine whether all time steps should be returned

* Tue Feb  9 2016 Tuomo Lauri <tuomo.lauri@fmi.fi> - 16.2.9-1.fmi
- Using TimeSeries::None as a default type in TimeSeries::Value;

* Tue Feb  2 2016 Tuomo Lauri <tuomo.lauri@fmi.fi> - 16.2.2-1.fmi
- Timeseries value has now None-type to signify missing data

* Sat Jan 23 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.1.23-1.fmi
- Reimplemented ParameterFactory singleton without using Fmi::Singleton

* Fri Jan 22 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.1.22-1.fmi
- Avoid locale locks when formatting access log time stamps

* Mon Jan 18 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.1.18-1.fmi
- newbase API changed, full recompile

* Mon Dec 14 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.12.14-1.fmi
- Added last_modified method to FileCache

* Thu Nov 26 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.11.26-1.fmi
- Now ignoring explicitly set parameters when serializing POST-requests
  Body must be now set explicitly when constructing POST-requests.
  This prevents confusion if both content and GET parameters are used.

* Wed Nov 18 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.11.18-1.fmi
- BrainStormPlugin now receives a const HTTP Request
- More precise constness handling in HTTP classes

* Tue Nov 10 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.11.10-1.fmi
- Avoid using string streams to avoid global std::locale locks
- Use a global const regex instead of building one in loops to avoid locks

* Mon Nov  9 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.11.9-1.fmi
- Using fast case conversion without locale locks when possible

* Wed Nov  4 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.11.4-1.fmi
- Removed use of stringstream from HTTP Response accessor
- Avoid substr if possible when processing JSON expansion for speed

* Thu Oct 22 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.10.22-1.fmi
- Added setter for WXML formatter type

* Tue Sep 29 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.9.29-1.fmi
- Added covertype parameter. Returns GlobCover enumerated value for the given coordinate
- Fixed date time table formatting

* Thu Aug 27 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.8.27-1.fmi
- Added TimeSeriesGeneratorCache

* Tue Aug 25 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.8.25-1.fmi
- Use unique_ptr instead of shared_ptr when possible for speed

* Mon Aug 24 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.8.24-1.fmi
- Fixed optional_unsigned_long and required_unsigned_long APIs

* Tue Aug 18 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.8.18-1.fmi
- Use time formatters from macgyver to avoid global locks from sstreams
- Use ASCII insensitive comparisons for HTTP parameters instead of locale dependent ones

* Mon Aug 17 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.8.17-1.fmi
- Use -fno-omit-frame-pointer to improve perf use

* Fri Aug 14 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.8.14-2.fmi
- Allow spaces when parsing bounding box strings

* Fri Aug 14 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.8.14-1.fmi
- Avoid boost::lexical_cast, Fmi::number_cast and std::ostringstream for speed

* Tue Aug  4 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.8.4-1.fmi
- Moved TaggedLocation from Geoengine
- Added integer type to timeseries variant
- Added way to control lonlat-type formatting to TableFeeder

* Fri Jun 26 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.6.26-1.fmi
- Added weathersymbol metaparameter (= WeatherSymbol3 + night information)

* Thu Jun 25 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.6.25-1.fmi
- JSON::expand can now be case insensitive to query string options

* Tue Jun 23 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.6.23-1.fmi
- Location datamembers are no longer const to enable modification of details
- LocationPtr now points to a const Location
- Added copy constructor and assignment operators for Location

* Mon May 25 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.5.25-1.fmi
- Imported Obsengine-related parameters to ParameterFactory
- Added nan-ignoring aggregations

* Wed Apr 29 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.4.29-1.fmi
- Spine now handles parameter option parsing
- Added covertype to Location object

* Tue Apr 14 2015 Santeri Oksman <santeri.oksman@fmi.fi> - 15.4.14-1.fmi
- New release to enable observation cache

* Thu Apr  9 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.4.9-1.fmi
- newbase API changed

* Wed Apr  8 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.4.8-1.fmi
- Added dem-field to location object
- Added new dem-based constructor for location object
- Dynamic linking of smartmet libraries

* Tue Mar 24 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.3.24-1.fmi
- Fixed bug in response (and request) parsing (too relaxed header parsing)

* Mon Mar 23 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.3.23-1.fmi
- Fixed HTTP response parsing
- Added dem-parameter
- Added tdem-parameter (temperature with topography correction)

* Wed Feb 25 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.2.25-1.fmi
- Fixed bug in HTTP request string serialization

* Tue Feb 24 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.2.24-1.fmi
- Recompiled due to newbase changes

* Mon Feb 16 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.2.16-1.fmi
- Added hybrid memory-filesystem cache object to Spine
- Added FileCache and Json from Dali
- Added HTTP request string overrides to Json objects

* Mon Dec 15 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.12.15-1.fmi
- Modified Table not to use a static for empty array values (core dump suspect)

* Thu Nov 13 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.11.13-1.fmi
- Recompiled due to newbase API change in NewArea methods

* Fri Oct 24 2014 Tuomo Lauri <tuomo.lauri@fmi.fi> - 14.10.24-1.fmi
- removeParameter function added in HTTP::Request

* Tue Sep  9 2014 Santeri Oksman <santeri.oksman@fmi.fi> - 14.9.9-1.fmi
- Serialize more station parameters.

* Fri Aug 29 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.8.29-1.fmi
- Added calculation of hashes for various boost datatypes

* Tue Aug 26 2014 Anssi Reponen <anssi.reponen@fmi.fi> - 14.8.26-2.fmi
- Corrected handling of missing values during aggregation
- Corrected handling of timesteps in the beginning and in the end of timeseries

* Tue Aug 26 2014 Tuomo Lauri <tuomo.lauri@fmi.fi> - 14.8.26-1.fmi
- Incorporated Anssi's fix to timeseries NaN handling

* Wed Aug  6 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.8.6-2.fmi
- Use the latest GDAL library
- Catching thrown messages when access log file is not possible to open.

* Mon Jun 30 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.6.30-1.fmi
- Server no longer attempts to open log files if defaultloggin=false
- PluginTest no longer stripp POST requests

* Wed May 28 2014 Santeri Oksman <santeri.oksman@fmi.fi> - 14.5.28-1.fmi
- Recompile due new WeatherSymbol parameter

* Wed May 21 2014 Tuomo Lauri <tuomo.lauri@fmi.fi> - 14.5.21-1.fmi
- RadarPrecipitation1h is now an alias of Precipitation1h. Because Ilmanet.

* Wed May 14 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.5.14-1.fmi
- Used shared macgyver and locus libraries

* Tue May  6 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.5.7-1.fmi
- Timeparser hotfix

* Mon Apr 28 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.4.28-1.fmi
- Time series aggregation functionality moved here from QEngine
- Time series output functionality added: inserting and formatting time series into Table or stdout
- Paramater class re-factored: Parameter functions moved to own file

* Thu Apr 17 2014 Tuomo Lauri <tuomo.lauri@fmi.fi> - 14.4.17-1.fmi
- Removed features related to log rotation, logrotate handles them

* Wed Apr 16 2014 Tuomo Lauri <tuomo.lauri@fmi.fi> - 14.4.16-1.fmi
- Added request log flushing to disk

* Thu Feb 27 2014 Tuomo Lauri <tuomo.lauri@fmi.fi> - 14.2.27-1.fmi
- Recompile due to new time parsing in macgyver

* Mon Feb 17 2014 Tuomo Lauri <tuomo.lauri@fmi.fi> - 14.2.17-2.fmi
- Fixed bugs in parameter name conversions

* Mon Feb 17 2014 Tuomo Lauri <tuomo.lauri@fmi.fi> - 14.2.17-1.fmi
- Meta parameter names are now case insensitive too

* Mon Feb 3 2014 Mikko Visa <mikko.visa@fmi.fi> - 14.2.3-3.fmi
- Open data release 2014-02-03
- HTTP Request parser now accepts parameters with missing equals-sign
- Added time offset forwards for aggregation
- Added Integ function

* Mon Jan 20 2014 Tuomo Lauri <tuomo.lauri@fmi.fi> - 14.1.20-1.fmi
- HTTP parser now accepts (and ignores) stray '&' - characters after the resource

* Tue Jan 14 2014 Tuomo Lauri <tuomo.lauri@fmi.fi> - 14.1.14-2.fmi
- Fixed bug regarding url parameter decoding

* Tue Jan 14 2014 Tuomo Lauri <tuomo.lauri@fmi.fi> - 14.1.14-1.fmi
- HTTP parser is now more permissive

* Mon Jan 13 2014 Santeri Oksman <santeri.oksman@fmi.fi> - 14.1.13-2.fmi
- Rebuild with newer macgyver.

* Mon Jan 13 2014 Santeri Oksman <santeri.oksman@fmi.fi> - 14.1.13-1.fmi
- HTTP Request and Response parsing is implemented in Boost Spirit
- Added water to snow conversion parameters Snow1h, Snow1hUpper, Snow1hLower
- Fixed time series generator to handle starttime=data and endtime=data

* Thu Dec 12 2013 Tuomo Lauri <tuomo.lauri@fmi.fi> - 13.12.12-1.fmi
- Latitude and longitude are now metaparameters to enable aggregations

* Mon Nov 25 2013 Mika Heiskanen <mika.heiskanen@fmi.fi> - 13.11.25-1.fmi
- Added parameters modtime and mtime, which are equivalent

* Tue Nov 19 2013 Tuomo Lauri <tuomo.lauri@fmi.fi> - 13.11.19-1.fmi
- Recompiled due to new parameters in newbase

* Tue Nov  5 2013 Mika Heiskanen <mika.heiskanen@fmi.fi> - 13.11.5-1.fmi
- Added isSYKEStation field to Station
- Parameters for moonrise and moonset
- Created quality code conversion class.
- HTTP getMethod now returns an enum, getMethodString returns string representation
- Added some colour to log messages
- Moved TemplateFormatter and TypeName to macgyver

* Wed Oct 9 2013 Tuomo Lauri  <tuomo.lauri@fmi.fi> - 13.10.9-1.fmi
- Parallelized Reactor construction process
- Removed threaded server type as unused
- HTTP Response gateway status is no longer a public member
- Added daylength to ParameterFactory
- Added Thread.h header for common mutex and lock defintions

* Wed Sep 18 2013 Tuomo Lauri  <tuomo.lauri@fmi.fi> - 13.9.18-1.fmi
- Improved streamer status handling

* Fri Sep 6 2013 Tuomo Lauri   <tuomo.lauri@fmi.fi> - 13.9.6-1.fmi
- Fixed Wxml formatter timestring for good

* Tue Sep 3 2013 Anssi Reponen <anssi.reponen@fmi.fi> - 13.9.3-1.fmi
- setMissingText function added to ValueFormatter

* Wed Aug 28 2013 Tuomo Lauri <tuomo.lauri@fmi.fi> - 13.8.28-1.fmi
- Aggregation-related improvements

* Fri Aug 23 2013 Tuomo Lauri <tuomo.lauri@fmi.fi> - 13.8.23-1.fmi
- Fixed HourlyMaximumWindSpeed parameter aliasing

* Thu Aug 15 2013 Tuomo Lauri <tuomo.lauri@fmi.fi> - 13.8.15-1.fmi
- Added server callback hooks to Reactor
- Added backend stream status checking functionality to Response

* Mon Aug 12 2013 Mika Heiskanen <mika.heiskanen@fmi.fi> - 13.8.12-1.fmi
- Added status checks for ContentStreamer

* Thu Aug  8 2013 Mika Heiskanen <mika.heiskanen@fmi.fi> - 13.8.8-1.fmi
- Added hash functions to Parameter and Station for caching purposes

* Tue Jul 23 2013 Mika Heiskanen <mika.heiskanen@fmi.fi> - 13.7.23-1.fmi
- Recompiled due to thread safety fixes in newbase & macgyver

* Wed Jul  3 2013 Mika Heiskanen <mika.heiskanen@fmi.fi> - 13.7.3-1.fmi
- Update to boost 1.54
- Refactored options parser so that command line arguments again override the configuration file

* Sun Jun 23 2013 Mika Heiskanen <mika.heiskanen@fmi.fi> - 13.6.23-1.fmi
- Fixed constructors to use input parameters instead of member variables

* Mon Jun 17 2013 Tuomo Lauri    <tuomo.lauri@fmi.fi> - 13.6.17-1.fmi
- Station.h fix
- Fixed WXML formatting to detect locations with the same name

* Tue Jun  4 2013 Mika Heiskanen <mika.heiskanen@fmi.fi> - 13.6.4-1.fmi
- Fixed WXML formatter to group by geoid instead of the name

* Mon Jun  3 2013 Tuomo Lauri <tuomo.lauri@fmi.fi> - 13.6.3-1.fmi
- Various fixes

* Fri May 31 2013 Roope Tervo <roope.tervo@fmi.fi> - 13.5.31-1.fmi
- Try to missing thunder strikes by doing new package

* Fri May 24 2013 <mika.heiskanen@fmi.fi> - 13.5.24-1.fmi
- Fixes to time series generator defaults on timezones and start times

* Wed May 22 2013 <mika.heiskanen@fmi.fi> - 13.5.22-3.fmi
- Fixed Reactor not to require configuration variables

* Wed May 22 2013 <mika.heiskanen@fmi.fi> - 13.5.22-2.fmi
- PluginTest can now hande chunked responses too

* Wed May 22 2013 <andris.pavenis@fmi.fi> - 13.5.22-1.fmi
- Use ConfigBase in Reactor to avoid unnecessary C++ exceptions
- Time series generator now works more intelligently when generating time series starting from now

* Fri May 17 2013 <andris.pavenis@fmi.fi> - 13.5.17-1.fmi
- Fixed PluginTest

* Thu May 16 2013 <andris.pavenis@fmi.fi> - 13.5.16-1.fmi
- Table class hotfix

* Wed May 15 2013 lauri  <tuomo.lauri@fmi.fi> - 13.5.15-1.fmi
- Fixed logging functionality

* Tue May 14 2013 tervo <roope.tervo@fmi.fi> - 13.5.14-2.fmi
- BBox handling fixes

* Tue May 14 2013 oksman <santeri.oksman@fmi.fi> - 13.5.14-1.fmi
- Added serialization capability to Station.h

* Sat May 11 2013 oksman <santeri.oksman@fmi.fi> - 13.5.11-1.fmi
- Added type indicators to Station

* Fri May 10 2013 lauri <tuomo.lauri@fmi.fi> - 13.5.10-1.fmi
- Added try-catch-clause to content-length header interpretation

* Wed May 08 2013 lauri <tuomo.lauri@fmi.fi> - 13.5.8-1.fmi
- Slightly safer parseRequest-function

* Tue May 07 2013 oksman <santeri.oksman@fmi.fi> - 13.5.7-1.fmi
- Rebuild to get master and develop to the same stage.

* Mon Apr 22 2013 mheiskan <mika.heiskanen@fmi.fi> - 13.4.22-1.fmi
- Reactor now uses two thread pools, one for slow queries and one for fast ones

* Fri Apr 12 2013 lauri <tuomo.lauri@fmi.fi> - 13.4.12-1.fmi
- Added IP whitelist filtering to Reactor

* Mon Apr 8 2013 oksman <santeri.oksman@fmi.fi> - 13.4.8-1.fmi
- New beta build.

* Mon Mar 25 2013 mheiskan  <mika.heiskanen@fmi.fi> - 13.3.25-2.fmi
- Using macgyver to generate local date times gracefully

* Mon Mar 25 2013 lauri     <tuomo.lauri@fmi.fi> - 13.3.25-1.fmi
- Modification to IPFilter constructor

* Mon Mar 18 2013 lauri     <tuomo.lauri@fmi.fi> - 13.3.18-1.fmi
- HTTP Request parser now accepts GET parameters in a POST request

* Mon Mar 11 2013 lauri     <tuomo.lauri@fmi.fi> - 13.3.11-1.fmi
- Added IP Filter

* Thu Mar  7 2013 pavenis   <andris.pavenis@fmi.fi>
- Depend on dtl (http://code.google.com/p/dtl-cpp/)
- Fix timesteps option to work when timestep=data

* Tue Mar  5 2013 lauri     <tuomo.lauri@fmi.fi> - 13.3.5-1.fmi
- HTTP Request toString-method did not url-encode, now it does

* Wed Feb 27 2013 lauri     <tuomo.lauri@fmi.fi> - 13.2.27-1.fmi
- Made HTTP query parameters case-insensitive

* Fri Feb 22 2013 lauri     <tuomo.lauri@fmi.fi> - 13.2.22-1.fmi
- HTTP header keys are now used in case-insensitive manner

* Wed Feb 20 2013 lauri     <tuomo.lauri@fmi.fi> - 13.2.20.1-fmi
- Endtime is now included in the times generated by the TimeSeriesGenerator

* Mon Feb 11 2013 lauri     <tuomo.lauri@fmi.fi> - 13.2.11-1.fmi

* Fixed bug in TimeSeriesGeneratorOptions

* Wed Feb  6 2013 lauri     <tuomo.lauri@fmi.fi> - 13.2.6-1.fmi
- Added HTTP handling library for Synapse server
- Added ConfigBase for better configuration handling
- Added Value generic value type

* Tue Nov 13 2012 mheiskan <mika.heiskanen@fmi.fi> - 12.11.13-2.fmi
- Fixed DST handling in TimeSeriesGenerator

* Tue Nov 13 2012 lauri    <tuomo.lauri@fmi.fi> - 12.11.13-1.el6.fmi
- New boost::thread behaviour introduced in the newest Boost release, fixed in Reactor logging.
- Added convenience functions from WFS branch

* Wed Nov  7 2012 mheiskan <mika.heiskanen@fmi.fi> - 12.11.7-1.el6.fmi
- Upgrade to boost 1.52
- Dynamic library instead of a static one
- Added devel package for headers

* Mon Oct  8 2012 mheiskan <mika.heiskanen@fmi.fi> - 12.10.8-1.el6.fmi
- Added HtmlFormatter

* Tue Aug 14 2012 lauri    <tuomo.lauri@fmi.fi> - 12.8.14-1.el6.fmi
- XmlFormatter now escapes quotes

* Tue Aug  7 2012 lauri    <tuomo.lauri@fmi.fi> - 12.8.7-1.el6.fmi
- Merged LocationFormatter into Location
- Added <feature> to ParameterFactory
- Added <country> to Location

* Thu Aug 2 2012 lauri    <tuomo.lauri@fmi.fi> - 12.8.2-2.el6.fmi
- LocationFormatter now returns name if region is undefined

* Thu Aug 2 2012 lauri    <tuomo.lauri@fmi.fi> - 12.8.2-1.el6.fmi
- Renamed area to region in LocationFormatter to comply with ParameterFactory

* Wed Aug 1 2012 lauri    <tuomo.lauri@fmi.fi> - 12.8.1-1.el6.fmi
- Renamed timezone to tz in LocationFormatter

* Mon Jul 30 2012 lauri    <tuomo.lauri@fmi.fi> - 12.7.30-1.el6.fmi
- Removed unneeded features from LocationFormatter

* Mon Jul 23 2012 mheiskan <mika.heiskanen@fmi.fi> - 12.7.23-1.el6.fmi
- Added ApparentTemperature

* Fri Jul 20 2012 mheiskan <mika.heiskanen@fmi.fi> - 12.7.10-1.el6.fmi
- Implemented Table::empty(), which had only been declared

* Thu Jul  5 2012 mheiskan <mika.heiskanen@fmi.fi> - 12.7.5-1.el6.fmi
- Migration to boost 1.50

* Mon Jun 25 2012 mheiskan <mika.heiskanen@fmi.fi> - 12.6.25-1.el6.fmi
- Added LocationFormatter, removed LocationAccessor
- Fixed include path and linked libraries
- Changed some parts of the API to use double instead of float

* Thu Jun 21 2012 lauri <tuomo.lauri@fmi.fi> - 12.6.21-1.el6.fmi
- Added LocationAccessor for easier access to Location - objects.

* Fri Jun 8 2012 oksman <santeri.oksman@fmi.fi> - 12.6.8-1.el6.fmi
- Always enclose json with array braces ([]), even with one entry.

* Tue Apr 10 2012 mheiskan <mika.heiskanen@fmi.fi> - 12.4.10-1.el5.fmi
- Using boost::math::isfinite to check that "nan" does not slip through to XML

* Wed Apr  4 2012 mheiskan <mika.heiskanen@fmi.fi> - 12.4.4-1.el6.fmi
- Added SummerSimmerIndex, SSI and FeelsLike

* Mon Apr  2 2012 mheiskan <mika.heiskanen@fmi.fi> - 12.4.2-1.el6.fmi
- Upgraded to latest macgyver

* Sat Mar 31 2012 mheiskan <mika.heiskanen@fmi.fi> - 12.3.31-1.el5.fmi
- Upgraded to boost 1.49

* Tue Jan 31 2012 mheiskan <mika.heiskanen@fmi.fi> - 12.1.31-2.el5.fmi
- WXML now outputs -INF, INF and NaN as xs:float types as per standard
- ValueFormatter now ingores missingtext option for the WXML format

* Thu Jan 12 2012 oksman <santeri.oksman@fmi.fi> - 12.1.12-1.el5.fmi
- Added rwsid field to Station.

* Tue Dec 27 2011 mheiskan <mika.heiskanen@fmi.fi> - 11.12.27-2.el5.fmi
- columns() and rows() now work for empty tables too

* Wed Dec 21 2011 mheiskan <mika.heiskanen@fmi.fi> - 11.12.21-1.el6.fmi
- Added Table class, SparseTable is too slow

* Tue Aug 16 2011 mheiskan <mika.heiskanen@fmi.fi> - 11.8.16-1.el5.fmi
- Upgrade to boost 1.47 and latest newbase

* Tue Jul 26 2011 oksman <santeri.oksman@fmi.fi> - 11.7.26-1.el5.fmi
- Added stationDirection field to Station.

* Wed Jul 20 2011 oksman <santeri.oksman@fmi.fi> - 11.7.20-1.el5.fmi
- Added region and iso2 fields to Station.

* Thu Mar 24 2011 mheiskan <mika.heiskanen@fmi.fi> - 11.3.24-2.el5.fmi
- Upgrade to boost 1.46

* Thu Mar 24 2011 oksman <santeri.oksman@fmi.fi> - 11.3.24-1.el5.fmi
- Added field timezone to Station.

* Wed Mar 23 2011 oksman <santeri.oksman@fmi.fi> - 11.3.23-1.el5.fmi
- WxmlFormatter handles also observations now.

* Tue Jan 25 2011 oksman <santeri.oksman@fmi.fi> - 11.1.25-1.el5.fmi
- Added Station struct for observation station handling

* Tue Jan 18 2011 mheiskan <mika.heiskanen@fmi.fi> - 11.1.18-1.el5.fmi
- Refactored query string parsing

* Thu Oct 28 2010 mheiskan <mika.heiskanen@fmi.fi> - 10.10.28-1.el5.fmi
- Updated macgyver API forces recompile

* Tue Sep 14 2010 mheiskan <mika.heiskanen@fmi.fi> - 10.9.14-1.el5.fmi
- Upgrade to boost 1.44

* Mon Aug  9 2010 mheiskan <mika.heiskanen@fmi.fi> - 10.8.9-1.el5.fmi
- Switched to use Fmi::number_cast

* Wed Jul 21 2010 mheiskan <mika.heiskanen@fmi.fi> - 10.7.21-1.el5.fmi
- Added configuration value xml.tag for XmlFormatter

* Tue Jul  6 2010 mheiskan <mika.heiskanen@fmi.fi> - 10.7.6-1.el5.fmi
- Wxml format now expects input to contain latlon info too

* Thu Apr 29 2010 mheiskan <mika.heiskanen@fmi.fi> - 10.4.29-1.el5.fmi
- Added SparseTable and related formatting tools

* Fri Jan 15 2010 mheiskan <mika.heiskanen@fmi.fi> - 10.1.15-1.el5.fmi
- Upgrade to boost 1.41

* Tue Jul 14 2009 mheiskan <mika.heiskanen@fmi.fi> - 9.7.14-1.el5.fmi
- Upgrade to boost 1.39

* Wed May 27 2009 westerba <antti.westerberg@fmi.fi> - 9.3.27-1.el5.fmi
- Full rebuild release of Brainstorm

* Wed Mar 25 2009 mheiskan <mika.heiskanen@fmi.fi> - 9.3.25-1.el5.fmi
- Full rebuild release of Brainstorm

* Fri Dec 19 2008 mheiskan <mika.heiskanen@fmi.fi> - 8.12.19-1.el5.fmi
- Moved time tools to macgyver library for more common use

* Wed Nov 19 2008 westerba <antti.westerberg@fmi.fi> - 8.11.19-1.el5.fmi
- New API version and epoch time tools removed as unnecessary

* Mon Oct  6 2008 mheiskan <mika.heiskanen@fmi.fi> - 8.10.6-1.el5.fmi
- Initial build
