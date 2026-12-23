# make            compila ./legio     (antes: terceros/mupdf.sh .trabajo)
# make asan       ./legio-asan, con ASan y UBSan      make tsan   ./legio-tsan
#                 en Linux, `setarch -R ./legio-tsan …`: sin eso puede no arrancar (código 66 o 139) y parecer que no hay avisos
CC     ?= cc
MUPDF  ?= .trabajo/mupdf-1.28.7-source
O      ?= .trabajo/obj
SAL    ?= legio
SO     := $(shell uname -s)
CPU    ?= $(if $(filter Darwin,$(SO)),-mcpu=apple-m1,-march=native)
AVISOS := -Wall -Wextra -Wno-clobbered -Wno-unknown-warning-option
OPT    ?= -O3 -DNDEBUG
BASE    = -std=gnu17 $(OPT) $(CPU) -pthread -fvisibility=hidden $(AVISOS) $(EXTRA) -I$(MUPDF)/include -MMD
EXACTO := -ffp-contract=off -fno-math-errno -fno-trapping-math
APROX  := -ffast-math -fno-finite-math-only
MU     ?= $(MUPDF)/build/release
ifneq ($(SO),Darwin)
BASE   += -D_GNU_SOURCE
endif
FUENTES := $(wildcard motor/*.c) $(wildcard rutas/*/*.c) adaptador/principal.c
OBJ    := $(FUENTES:%.c=$(O)/%.o)
.PHONY: todo asan tsan limpia
todo: $(SAL)
$(SAL): $(OBJ) $(MU)/libmupdf.a
	$(CC) $(OPT) $(CPU) $(EXTRA) -pthread $(OBJ) $(MU)/libmupdf.a $(MU)/libmupdf-third.a -lm -o $@
# Solo la cobertura y la mezcla admiten matemáticas aproximadas.
$(O)/motor/pinta.o: MODO = $(APROX)
$(O)/%.o: %.c Makefile
	@mkdir -p $(dir $@)
	$(CC) $(BASE) $(or $(MODO),$(EXACTO)) -c $< -o $@
asan:
	$(MAKE) SAL=legio-asan O=.trabajo/obj-asan MU=$(MUPDF)/build/sanitize-release OPT="-O1 -g" EXTRA="-fsanitize=address,undefined -fno-omit-frame-pointer"
tsan:
	$(MAKE) SAL=legio-tsan O=.trabajo/obj-tsan OPT="-O1 -g" EXTRA="-fsanitize=thread"
limpia:
	rm -rf .trabajo/obj .trabajo/obj-asan .trabajo/obj-tsan legio legio-asan legio-tsan
-include $(OBJ:.o=.d)
