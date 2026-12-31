# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
# build.mk: the pages for man, see man/README.md

# The sources are in man/<language>. MAN_DIR has the finished pages in the same
# directories, "make disk" and "make dist" copy it to \dos\man
MAN_LANGUAGES = en de
MAN_DIR       = man/disk
MAN_SOURCES   = $(foreach l,$(MAN_LANGUAGES),$(wildcard man/$(l)/*.1))
MAN_PAGES     = $(MAN_SOURCES:man/%.1=$(MAN_DIR)/%.txt) \
                $(MAN_LANGUAGES:%=$(MAN_DIR)/%/index.txt)

# Write to another file first, so that an error does not leave half a page
$(MAN_DIR)/%.txt: man/%.1 man/format.pl
	@mkdir -p $(@D)
	perl man/format.pl page $< > $@.new && mv $@.new $@

define MAN_INDEX
$(MAN_DIR)/$(1)/index.txt: $(wildcard man/$(1)/*.1) man/format.pl
	@mkdir -p $$(@D)
	perl man/format.pl index $(wildcard man/$(1)/*.1) > $$@.new && mv $$@.new $$@

endef
$(eval $(foreach l,$(MAN_LANGUAGES),$(call MAN_INDEX,$(l))))

all: $(MAN_PAGES)
CLEAN_FILES += $(MAN_PAGES)

# The same pages for GitHub. They are in git, so call this after changes in man
docs:
	@for l in $(MAN_LANGUAGES); do \
	    mkdir -p docs/man/$$l && rm -f docs/man/$$l/*.md || exit 1; \
	    for f in man/$$l/*.1; do \
	        perl man/format.pl markdown $$f > docs/man/$$l/$$(basename $$f .1).md || exit 1; \
	    done; \
	    perl man/format.pl markdown-index man/$$l/*.1 > docs/man/$$l/README.md || exit 1; \
	done
	@echo "docs/man is up to date"
.PHONY: docs
