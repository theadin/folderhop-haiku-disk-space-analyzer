## FolderHop - run "make" on Haiku. The program is written to the build folder.
##
## This does not use Haiku's makefile engine, because that is a separate package
## which is not always installed.

NAME = FolderHop
BUILD_DIR ?= build

# The source files and the resource definitions (signature, version, file types, icon).
SRCS = \
	AboutWindow.cpp \
	AnimatedIconView.cpp \
	App.cpp \
	CsvExporter.cpp \
	FileActions.cpp \
	MainWindow.cpp \
	PercentBar.cpp \
	Scanner.cpp \
	SizeListViews.cpp \
	SizeNode.cpp
RDEFS = FolderHop.rdef Icon.rdef

# ColumnListView.h is a private Haiku header, so its folder must be added here.
PRIVATE_HEADERS := $(shell findpaths -e B_FIND_PATH_HEADERS_DIRECTORY private/interface)
INCLUDES = $(addprefix -I,$(PRIVATE_HEADERS))

# columnlistview is a static library from the haiku_devel package.
LIBS = -lcolumnlistview -lbe -ltracker -llocalestub

# Four-letter message codes are normal on Haiku, so their warning is off.
CXX = g++
CXXFLAGS = -std=gnu++17 -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-multichar

PROGRAM = $(BUILD_DIR)/$(NAME)
OBJS = $(SRCS:%.cpp=$(BUILD_DIR)/%.o)
RSRC = $(BUILD_DIR)/$(NAME).rsrc

# Where "make install" puts the program and its links.
HOME_DIR = /boot/home
APPS_DIR = $(HOME_DIR)/config/non-packaged/apps
MENU_DIR = $(HOME_DIR)/config/settings/deskbar/menu/Applications
DESKTOP_DIR = $(HOME_DIR)/Desktop

all: $(PROGRAM)

# Link the program, then add its resources and register its file type.
$(PROGRAM): $(OBJS) $(RSRC)
	$(CXX) -o $@ $(OBJS) $(LIBS)
	xres -o $@ $(RSRC)
	mimeset -f $@

# Compile one source file. -MMD also records which headers it uses.
$(BUILD_DIR)/%.o: %.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -MMD -MP -c -o $@ $<

# Compile the resource definitions.
$(RSRC): $(RDEFS) | $(BUILD_DIR)
	rc -o $@ $(RDEFS)

$(BUILD_DIR):
	mkdir -p $@

# Install the program for the current user, with links on the desktop and in the
# Applications menu of the Deskbar.
install: $(PROGRAM)
	mkdir -p $(APPS_DIR) $(MENU_DIR)
	copyattr -d $(PROGRAM) $(APPS_DIR)/$(NAME).new
	mv -f $(APPS_DIR)/$(NAME).new $(APPS_DIR)/$(NAME)
	ln -sfn $(APPS_DIR)/$(NAME) $(DESKTOP_DIR)/$(NAME)
	ln -sfn $(APPS_DIR)/$(NAME) $(MENU_DIR)/$(NAME)

# Remove exactly what "make install" added.
uninstall:
	rm -f $(DESKTOP_DIR)/$(NAME) $(MENU_DIR)/$(NAME) $(APPS_DIR)/$(NAME)

clean:
	rm -rf $(BUILD_DIR)

# Rebuild source files when a header they use has changed.
-include $(OBJS:.o=.d)

.PHONY: all install uninstall clean
