SUBNAME = spine
LIB = smartmet-$(SUBNAME)
SPEC = smartmet-library-$(SUBNAME)
INCDIR = smartmet/$(SUBNAME)

REQUIRES = gdal jsoncpp mariadb icu-i18n configpp

include $(or $(PREFIX),$(shell smartbuildcfg --prefix))/share/smartmet/devel/makefile.inc

# ISO C++ forbids casting between pointer-to-function and pointer-to-object
CFLAGS += -Wno-pedantic -Wno-deprecated-declarations

DEFINES = -DUNIX -D_REENTRANT

# ── OpenTelemetry C++ (optional) ─────────────────────────────────────────────
# Detection order:
#   1. System pkg-config modules from the opentelemetry-cpp-devel RPM
#      (https://github.com/fmidev/opentelemetry-cpp). The modules also pull
#      in the SDK, protobuf and the HTTP client, and their cflags define the
#      feature macros the exporter headers were built with.
#   2. Local build in third_party/opentelemetry-cpp/install, which installs
#      the same pkg-config modules (see docs/build-opentelemetry.md)
#
OTEL_PC := opentelemetry_exporter_otlp_http opentelemetry_exporter_otlp_http_metric
OTEL_LOCAL := $(CURDIR)/third_party/opentelemetry-cpp/install
OTEL_LOCAL_LIBDIR := $(firstword $(wildcard $(OTEL_LOCAL)/lib64 $(OTEL_LOCAL)/lib))

ifeq ($(shell pkg-config --exists $(OTEL_PC) 2>/dev/null && echo yes),yes)
  DEFINES  += -DSMARTMET_SPINE_OPENTELEMETRY
  CFLAGS   += $(shell pkg-config --cflags $(OTEL_PC))
  LIBS     += $(shell pkg-config --libs   $(OTEL_PC))
else ifneq ($(and $(OTEL_LOCAL_LIBDIR),$(wildcard $(OTEL_LOCAL_LIBDIR)/pkgconfig/opentelemetry_exporter_otlp_http.pc)),)
  OTEL_LOCAL_PKG := PKG_CONFIG_PATH=$(OTEL_LOCAL_LIBDIR)/pkgconfig pkg-config
  DEFINES  += -DSMARTMET_SPINE_OPENTELEMETRY
  CFLAGS   += $(shell $(OTEL_LOCAL_PKG) --cflags $(OTEL_PC))
  LIBS     += $(shell $(OTEL_LOCAL_PKG) --libs   $(OTEL_PC)) -Wl,-rpath,$(OTEL_LOCAL_LIBDIR)
endif
# ─────────────────────────────────────────────────────────────────────────────

# Common library compiling template

LIBS += $(PREFIX_LDFLAGS) \
	-lsmartmet-gis \
	-lsmartmet-newbase \
	-lsmartmet-macgyver \
	-ldouble-conversion \
	-lboost_regex \
	-lboost_timer \
	-lboost_chrono \
	-lboost_thread \
	-lboost_program_options \
	-lboost_locale \
	-lctpp2 \
	$(REQUIRED_LIBS) \
	-lbacktrace \
	-ldl \
	-lrt

# What to install

LIBFILE = lib$(LIB).so

PROGS = smartmet_plugin_test

# Compilation directories

vpath %.cpp $(SUBNAME) app
vpath %.h $(SUBNAME)
vpath %.o $(objdir)

# The files to be compiled

SRCS = $(wildcard $(SUBNAME)/*.cpp)
HDRS = $(wildcard $(SUBNAME)/*.h)
OBJS = $(patsubst $(SUBNAME)/%.cpp,obj/%.o,$(SRCS))

INCLUDES := -Iinclude $(INCLUDES)

.PHONY: test rpm

# The rules

all: objdir $(LIBFILE)
	$(MAKE) -C app

debug: all
release: all
profile: all

$(LIBFILE): $(OBJS)
	$(CXX) $(CFLAGS) -shared -rdynamic -o $(LIBFILE) $(OBJS) $(LIBS)
	@echo Checking $(LIBFILE) for unresolved references
	@if ldd -r $(LIBFILE) 2>&1 | c++filt | grep ^undefined\ symbol |\
			grep -Pv ':\ __(?:(?:a|t|ub)san_|sanitizer_)'; \
	then \
		rm -v $(LIBFILE); \
		exit 1; \
	fi

smartmet_plugin_test: obj/SmartmetPluginTest.o $(LIBFILE)
	$(CXX) $(CFLAGS) -o $@ $* -L. -lsmartmet-spine -lboost_program_options $(CONFIGPP_LIBS) -lpthread

clean:
	rm -f $(LIBFILE) $(OBJS) $(patsubst obj/%.o,obj/%.d,$(OBJS)) *~ $(SUBNAME)/*~
	$(MAKE) -C app $@
	$(MAKE) -C test $@

format:
	clang-format -i -style=file $(SUBNAME)/*.h $(SUBNAME)/*.cpp test/*.cpp
	$(MAKE) -C app $@

install:
	@mkdir -p $(includedir)/$(INCDIR)
	@list='$(HDRS)'; \
	for hdr in $$list; do \
	  HDR=$$(basename $$hdr); \
	  echo $(INSTALL_DATA) $$hdr $(includedir)/$(INCDIR)/$$HDR; \
	  $(INSTALL_DATA) $$hdr $(includedir)/$(INCDIR)/$$HDR; \
	done
	@mkdir -p $(libdir)
	echo $(INSTALL_PROG) $(LIBFILE) $(libdir)/$(LIBFILE)
	$(INSTALL_PROG) $(LIBFILE) $(libdir)/$(LIBFILE)
	@mkdir -p $(datadir)/smartmet/explorer
	$(INSTALL_DATA) explorer/explorer.js explorer/explorer.css explorer/basemap*.json explorer/explorer-*.js $(datadir)/smartmet/explorer/
	@mkdir -p $(datadir)/smartmet/config-schema
	$(INSTALL_DATA) cnf/config-schema.json $(datadir)/smartmet/config-schema/spine.json
	$(MAKE) -C app $@

test:
	$(MAKE) -C test $@

rpm: clean $(SPEC).spec
	rm -f $(SPEC).tar.gz # Clean a possible leftover from previous attempt
	tar -czvf $(SPEC).tar.gz --exclude test --exclude-vcs --transform "s,^,$(SPEC)/," *
	rpmbuild -tb $(SPEC).tar.gz
	rm -f $(SPEC).tar.gz

.SUFFIXES: $(SUFFIXES) .cpp

objdir:
	mkdir -p $(objdir)

obj/%.o : %.cpp
	@mkdir -p $(objdir)
	$(CXX) $(CFLAGS) $(INCLUDES) -c -MD -MF $(patsubst obj/%.o, obj/%.d, $@) -MT $@ -o $@ $<

ifneq ($(wildcard obj/*.d),)
-include $(wildcard obj/*.d)
endif
