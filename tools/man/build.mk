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

# Other names, such as mkdir for md: a file with only the line ".so md.1"
MAN_ALIASES := $(shell grep '^\.so ' $(MAN_SOURCES) /dev/null | sed 's/\.1:\.so /:/')

define MAN_ALIAS
$(MAN_DIR)/$(patsubst man/%,%,$(word 1,$(subst :, ,$(1)))).txt: $(dir $(1))$(word 2,$(subst :, ,$(1)))

endef
$(eval $(foreach a,$(MAN_ALIASES),$(call MAN_ALIAS,$(a))))

all: $(MAN_PAGES)
CLEAN_FILES += $(MAN_PAGES)

# The same pages for GitHub. They are in git, so call this after changes in man. It
# also tells which programs have no page yet. The table of the BDOS functions comes from
# docs/bdos/functions.txt, this fails if it does not match kernel/bdos.c
docs:
	@for l in $(MAN_LANGUAGES); do \
	    mkdir -p docs/man/$$l && rm -f docs/man/$$l/*.md || exit 1; \
	    for f in man/$$l/*.1; do \
	        grep -q '^\.so ' $$f && continue; \
	        perl man/format.pl markdown $$f > docs/man/$$l/$$(basename $$f .1).md || exit 1; \
	    done; \
	    perl man/format.pl markdown-index man/$$l/*.1 > docs/man/$$l/README.md || exit 1; \
	done
	@for l in $(MAN_LANGUAGES); do for t in $(notdir $(basename $(TOOL_FILES))); do \
	    test -e man/$$l/$$t.1 || echo "There is no page man/$$l/$$t.1"; \
	done; done
	@perl docs/bdos/format.pl
	@echo "docs/man and docs/bdos are up to date"
.PHONY: docs
