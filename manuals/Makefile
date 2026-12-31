# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
#
# make         build all manuals, the PDF files go to build/
# make de      only the German ones, make en only the English ones
# make clean   delete everything built
#
# Needs LuaLaTeX with latexmk (TeX Live or MacTeX), mandoc and perl

LANGUAGES = de en
PDF_de = build/retro-dos-benutzerhandbuch.pdf
PDF_en = build/retro-dos-user-manual.pdf

PAGES_de := $(shell grep -L '^\.so ' ../man/de/*.1)
PAGES_en := $(shell grep -L '^\.so ' ../man/en/*.1)

all: $(LANGUAGES)
de: $(PDF_de)
en: $(PDF_en)

# The commit the manual was built from, for the title page
VERSION := $(shell git log -1 --date=format:%Y-%m-%d --format='%cd (%h)' 2>/dev/null)

define MANUAL
build/user-$(1)/man/%-ref.tex: ../man/$(1)/%.1 common/man2tex.pl
	@mkdir -p $$(@D)
	@perl common/man2tex.pl ref $$< > $$@.new && mv $$@.new $$@

build/user-$(1)/man/%-full.tex: ../man/$(1)/%.1 common/man2tex.pl
	@mkdir -p $$(@D)
	@perl common/man2tex.pl full $$< > $$@.new && mv $$@.new $$@

$(PDF_$(1)): $(wildcard common/* user/images/* user/$(1)/*.tex user/$(1)/programs/*.tex) \
             $(foreach k,ref full,$(patsubst ../man/$(1)/%.1,build/user-$(1)/man/%-$(k).tex,$(PAGES_$(1))))
	@printf '%s' '$(VERSION)' > build/user-$(1)/version.tex
	cd user/$(1) && TEXINPUTS=.:../../common:../../build/user-$(1):..: \
	    latexmk -lualatex -interaction=nonstopmode -halt-on-error -quiet \
	    -outdir=../../build/user-$(1) manual.tex
	cp build/user-$(1)/manual.pdf $$@
endef
$(foreach l,$(LANGUAGES),$(eval $(call MANUAL,$(l))))

clean:
	rm -rf build

.PHONY: all $(LANGUAGES) clean
