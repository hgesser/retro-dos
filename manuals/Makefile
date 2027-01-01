# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
#
# make             build all manuals, the PDF files go to build/
# make de          only the German ones, make en only the English ones
# make user        only the user manual, make developer only the developer manual
# make check       compile the programs in developer/snippets. Needs "make" in .. first
# make clean       delete everything built
#
# Needs LuaLaTeX with latexmk (TeX Live or MacTeX), mandoc and perl

BOOKS     = user developer
LANGUAGES = de en
PDF_user_de      = build/retro-dos-benutzerhandbuch.pdf
PDF_user_en      = build/retro-dos-user-manual.pdf
PDF_developer_de = build/retro-dos-entwicklerhandbuch.pdf
PDF_developer_en = build/retro-dos-developer-manual.pdf

PAGES_de := $(shell grep -L '^\.so ' ../man/de/*.1)
PAGES_en := $(shell grep -L '^\.so ' ../man/en/*.1)

# What only one of the manuals needs
MORE_developer_de = $(wildcard developer/snippets/*.c ../devel/examples/*) \
                    $(addprefix ../kernel/,bdos.h devices.h image.h) \
                    $(addprefix build/developer-de/,bdos-calls.tex bdos-compare.tex bdos-part.h)
MORE_developer_en = $(subst -de/,-en/,$(MORE_developer_de))

all: $(BOOKS)

# The commit the manual was built from, for the title page
VERSION := $(shell git log -1 --date=format:%Y-%m-%d --format='%cd (%h)' 2>/dev/null)

# $(1) = manual, $(2) = language
define MANUAL
$(1) $(2): $(PDF_$(1)_$(2))

build/$(1)-$(2)/man/%-ref.tex: ../man/$(2)/%.1 common/man2tex.pl
	@mkdir -p $$(@D)
	@perl common/man2tex.pl ref $$< > $$@.new && mv $$@.new $$@

build/$(1)-$(2)/man/%-full.tex: ../man/$(2)/%.1 common/man2tex.pl
	@mkdir -p $$(@D)
	@perl common/man2tex.pl full $$< > $$@.new && mv $$@.new $$@

build/$(1)-$(2)/bdos-%.tex: ../docs/bdos/functions.txt ../docs/bdos/Functions.pm common/bdos2tex.pl
	@mkdir -p $$(@D)
	@perl common/bdos2tex.pl $$* $(2) > $$@.new && mv $$@.new $$@

# Without what is only for the kernel
build/$(1)-$(2)/bdos-part.h: ../kernel/bdos.h
	@mkdir -p $$(@D)
	@sed -n -e '/^\/\/ Call from a program/q' -e '/^\/\/ Errors/,$$$$p' $$< > $$@

$(PDF_$(1)_$(2)): $(wildcard common/* $(1)/images/* $(1)/$(2)/*.tex $(1)/$(2)/programs/*.tex) \
             $(MORE_$(1)_$(2)) \
             $(foreach k,ref full,$(patsubst ../man/$(2)/%.1,build/$(1)-$(2)/man/%-$(k).tex,$(PAGES_$(2))))
	@printf '%s' '$(VERSION)' > build/$(1)-$(2)/version.tex
	cd $(1)/$(2) && TEXINPUTS=.:../../common:../../build/$(1)-$(2):..: \
	    latexmk -lualatex -interaction=nonstopmode -halt-on-error -quiet \
	    -outdir=../../build/$(1)-$(2) manual.tex
	cp build/$(1)-$(2)/manual.pdf $$@
endef
$(foreach b,$(BOOKS),$(foreach l,$(LANGUAGES),$(eval $(call MANUAL,$(b),$(l)))))

check:
	@mkdir -p build/check
	@for f in developer/snippets/*.c; do \
	    ../devel/mac/tcc -Wall -Werror $$f -o build/check/`basename $$f .c`.com || exit 1; \
	done
	@echo "All programs in developer/snippets compile"

clean:
	rm -rf build

.PHONY: all $(BOOKS) $(LANGUAGES) check clean
