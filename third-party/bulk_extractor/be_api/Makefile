OUTLIB          = libbe_api.$(EXT)

CXXFLAGS       += -DLIBRARY_EXPORTS

LEVEL           = ../../../../cache_file
include $(LEVEL)/Makefile.inc
-include $(DEPS)

ifdef OS_WIN
LDFLAGS        += -static
else
INCLUDEDIRS    += nix
ARCHIVES       += $(DISTDIR)/be_api_nix.a
LIBS           += dl
endif

INCLUDEDIRS    += $(OS_NAME) \
                  . \
                  ../../../../cache_file/Include \
                  ../../../boost

LIBDIRS         = ../../../boost/stage/lib/$(OS_DIR)/static_$(conf)/x$(arch)

LIBS           += pthread \
                  boost_system \
                  boost_thread \
                  boost_filesystem \
                  boost_chrono

ARCHIVES       += $(DISTDIR)/be_api_$(OS_NAME).a
