CC ?= clang
CFLAGS ?= -std=c11 -I. -g -O2
LDFLAGS = -lm
TARGET = compiler

SRCS = Compiler_main.c \
       LEXER/Lex_action.c \
       LEXER/Lex_lexer.c \
       PARSER/Par_actions.c \
       PARSER/Par_parser.c \
       IR/SEMANTIC/Sem_action.c \
       IR/SEMANTIC/Sem_semantic.c \
       IR/TAC-CFG/Tac_action.c \
       IR/TAC-CFG/Tac_tac.c \
       IR/TAC-CFG/Cfg_action.c \
       IR/TAC-CFG/Cfg_cfg.c \
       IR/Local_optimization/reach_analysis.c \
       IR/Local_optimization/active_analysis.c \
       IR/Local_optimization/const_folding.c \
       IR/Local_optimization/goto_adding.c \
       IR/Local_optimization/clean_empty.c \
       IR/Local_optimization/reg_renaming.c \
       IR/Global_optimization/IN_SSA/dom_semi_analysis.c \
       IR/Global_optimization/IN_SSA/phiset_analysis.c \
       IR/Global_optimization/IN_SSA/SSA.c \
       IR/Global_optimization/IN_SSA/XX_Calling.c \
       IR/Global_optimization/SCCP.c \
       IR/Global_optimization/LICM.c \
       IR/Global_optimization/DCE.c \
       IR/Global_optimization/GVN.c \
       IR/Global_optimization/OUT_SSA.c \
       IR/Global_optimization/LOOP_tran.c \
       IR/Function_elim.c \
       IR/mov_cleaning.c \
       BACKEND/Reg_allocation.c \
       BACKEND/ASM.c \
       BACKEND/peephole.c

OBJS = $(SRCS:.c=.o)

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)
