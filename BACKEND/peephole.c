#define _POSIX_C_SOURCE 200809L//strdup
#include "Basic_datastructure.h"

#define MAX_LINES 50000
#define MAX_LINE_LEN 256
#define MAX_BLOCKS 5000

static int regidx(char *name){//标准分布
    if(strcmp(name,"x0")==0) return 0;
    if(strcmp(name,"ra")==0) return 1;
    if(strcmp(name,"sp")==0) return 2;
    if(strcmp(name,"t0")==0) return 5;
    if(strcmp(name,"t1")==0) return 6;
    if(strcmp(name,"t2")==0) return 7;
    if(strcmp(name,"s0")==0) return 8;
    if(strcmp(name,"s1")==0) return 9;
    if(strcmp(name,"a0")==0) return 10;
    if(strcmp(name,"a1")==0) return 11;
    if(strcmp(name,"a2")==0) return 12;
    if(strcmp(name,"a3")==0) return 13;
    if(strcmp(name,"a4")==0) return 14;
    if(strcmp(name,"a5")==0) return 15;
    if(strcmp(name,"a6")==0) return 16;
    if(strcmp(name,"a7")==0) return 17;
    if(strcmp(name,"s2")==0) return 18;
    if(strcmp(name,"s3")==0) return 19;
    if(strcmp(name,"s4")==0) return 20;
    if(strcmp(name,"s5")==0) return 21;
    if(strcmp(name,"s6")==0) return 22;
    if(strcmp(name,"s7")==0) return 23;
    if(strcmp(name,"s8")==0) return 24;
    if(strcmp(name,"s9")==0) return 25;
    if(strcmp(name,"s10")==0) return 26;
    if(strcmp(name,"s11")==0) return 27;
    if(strcmp(name,"t3")==0) return 28;
    if(strcmp(name,"t4")==0) return 29;
    if(strcmp(name,"t5")==0) return 30;
    if(strcmp(name,"t6")==0) return 31;
    return -1;
}

__uint32_t regads(char *name){
    int r=regidx(name);
    return (r>=0)?(1u<<r):0;
}

typedef struct{//单条语句
    char *text;
    char label[64];
    char opcode[16];
    char op[4][32];
    int  opnum;
    bool is_instr;
    bool is_branch;
    bool ifgoto;
    bool ifreturn;
    bool ifcall;
    bool ifstore;
    __uint32_t useset;
    __uint32_t defset;
    bool deleted;
    __uint32_t liveout;  
}Instr;

typedef struct{
    int start;
    int end;
    __uint32_t livein;
    __uint32_t liveout;
}asmblock;

char **lines=NULL;
int line_count=0;
Instr *instrs=NULL;
asmblock *blocks=NULL;
int block_count=0;

void parse_line(int idx){
    Instr *in=&instrs[idx];
    memset(in,0,sizeof(*in));
    char *buf=strdup(lines[idx]);
    in->text=buf;

    char *p=buf;
    while(*p==' ' || *p=='\t')p++;

    char *colon=strchr(p,':');
    if(colon){
        int len=colon-p;
        if(len>=64)len=63;
        strncpy(in->label,p,len);
        in->label[len]='\0';
        p=colon+1;
    }

    while(*p==' ' || *p=='\t')p++;
    if(*p=='\0' || *p=='\n'){
        in->is_instr=false;
        return;
    }
    if(*p =='.'){
        in->is_instr=false;
        return;
    }

    char mnemonic[16];
    if (sscanf(p, "%15s", mnemonic) != 1) { in->is_instr = false; return; }
    p += strlen(mnemonic);
    strncpy(in->opcode, mnemonic, 15);
    in->is_instr = true;

    int op_idx = 0;
    while(op_idx<3){
        while(*p==' ' || *p=='\t' || *p==',')p++;//跳过无意义符号
        if (*p == '\0' || *p == '\n') break;
        int j = 0;
        while (*p && *p != ',' && *p != '\n' && *p != ' ' && *p != '\t') {
            if (j < 31) in->op[op_idx][j++] = *p;
            p++;
        }
        in->op[op_idx][j] = '\0';
        op_idx++;
        if (*p == ',') p++;
    }
    in->opnum=op_idx;

    __uint32_t use=0, def=0;
    bool branch=false, jump=false, ret=false, call=false, store=false;
    char *op=in->opcode;

    if(strcmp(op,"li")==0 && in->opnum>=2){
        def=regads(in->op[0]);
    }
    else if(strcmp(op,"mv")==0 && in->opnum>=2){
        def=regads(in->op[0]);
        use=regads(in->op[1]);
    }
    else if((strcmp(op,"addw")==0 || strcmp(op,"subw")==0) && in->opnum>=3){
        def=regads(in->op[0]);
        use=regads(in->op[1]) | regads(in->op[2]);
    }
    else if ((strcmp(op, "add") == 0 || strcmp(op, "sub") == 0 ||
            strcmp(op, "sll") == 0 || strcmp(op, "srl") == 0 ||
            strcmp(op, "sra") == 0 || strcmp(op, "and") == 0 ||
            strcmp(op, "or") == 0 || strcmp(op, "xor") == 0) &&
            in->opnum >= 3) {
        def = regads(in->op[0]);
        use = regads(in->op[1]) | regads(in->op[2]);
    }
    else if ((strcmp(op, "slli") == 0 || strcmp(op, "srli") == 0 ||
            strcmp(op, "srai") == 0) && in->opnum >= 3) {
        def = regads(in->op[0]);
        use = regads(in->op[1]);
    }
    else if (strcmp(op, "addi") == 0 && in->opnum >= 3) {
        def = regads(in->op[0]);
        use = regads(in->op[1]);
    }
    else if (strcmp(op, "mul") == 0 && in->opnum >= 3) {
        def = regads(in->op[0]);
        use = regads(in->op[1]) | regads(in->op[2]);
    }
    else if ((strcmp(op, "div") == 0 || strcmp(op, "rem") == 0) &&
            in->opnum >= 3) {
        def = regads(in->op[0]);
        use = regads(in->op[1]) | regads(in->op[2]);
    }
    else if(strcmp(op,"addiw")==0 && in->opnum>=3){
        def=regads(in->op[0]);
        use=regads(in->op[1]);
    }
    else if(strcmp(op, "slliw") == 0 && in->opnum >= 3) {
        def = regads(in->op[0]);
        use = regads(in->op[1]);
    }
    else if (strcmp(op, "sraiw") == 0 && in->opnum >= 3) {
        def = regads(in->op[0]);
        use = regads(in->op[1]);
    }
    else if (strcmp(op, "slt") == 0 && in->opnum >= 3) {
        def = regads(in->op[0]);
        use = regads(in->op[1]) | regads(in->op[2]);
    }
    else if (strcmp(op, "seqz") == 0 && in->opnum >= 2) {
        def = regads(in->op[0]);
        use = regads(in->op[1]);
    }
    else if (strcmp(op, "snez") == 0 && in->opnum >= 2) {
        def = regads(in->op[0]);
        use = regads(in->op[1]);
    }
    else if (strcmp(op, "xori") == 0 && in->opnum >= 3) {
        def = regads(in->op[0]);
        use = regads(in->op[1]);
    }
    else if (strcmp(op, "andi") == 0 && in->opnum >= 3) {
        def = regads(in->op[0]);
        use = regads(in->op[1]);
    }
    else if (strcmp(op, "addi") == 0 && in->opnum >= 3) {
        def = regads(in->op[0]);
        use = regads(in->op[1]);
    }
    else if (strcmp(op, "la") == 0 && in->opnum >= 2) {
        def = regads(in->op[0]);
    }
    else if ((strcmp(op, "beqz") == 0 || strcmp(op, "bnez") == 0) && in->opnum >= 2) {
        use = regads(in->op[0]);
        branch = true;
    }
    else if (strcmp(op, "j") == 0) {
        jump = true;
    }
    else if (strcmp(op, "ret") == 0) {
        ret = true;
        use = regads("a0");
    }
    else if (strcmp(op, "call") == 0) {
        call = true;
        for (int r = 10; r <= 17; r++) use |= (1u << r);
        for (int r = 5; r <= 7; r++)   def |= (1u << r); 
        for (int r = 28; r <= 31; r++) def |= (1u << r); 
        for (int r = 10; r <= 17; r++) def |= (1u << r); 
        def |= (1u << 1); 
    }
    else if (strcmp(op, "lw") == 0 && in->opnum >= 2) {
        def = regads(in->op[0]);
        char *base = strchr(in->op[1], '(');
        if (base) {
            char bg[16]; int i = 0; base++;
            while (isalnum(*base) || *base == '_') bg[i++] = *base++;
            bg[i] = '\0';
            use |= regads(bg);
        }
    }
    else if (strcmp(op, "sw") == 0 && in->opnum >= 2) {
        use = regads(in->op[0]);
        char *base = strchr(in->op[1], '(');
        if (base) {
            char bg[16]; int i = 0; base++;
            while (isalnum(*base) || *base == '_') bg[i++] = *base++;
            bg[i] = '\0';
            use |= regads(bg);
        }
        store = true;
    }
    else if (strcmp(op, "sd") == 0 && in->opnum >= 2) {
        use = regads(in->op[0]);
        char *base = strchr(in->op[1], '(');
        if (base) {
            char bg[16]; int i = 0; base++;
            while (isalnum(*base) || *base == '_') bg[i++] = *base++;
            bg[i] = '\0';
            use |= regads(bg);
        }
        store = true;
    }
    else if (strcmp(op, "ld") == 0 && in->opnum >= 2) {
        def = regads(in->op[0]);
        char *base = strchr(in->op[1], '(');
        if (base) {
            char bg[16]; int i = 0; base++;
            while (isalnum(*base) || *base == '_') bg[i++] = *base++;
            bg[i] = '\0';
            use |= regads(bg);
        }
    }
    else if (strcmp(op, "mulw") == 0 && in->opnum >= 3) {
        def=regads(in->op[0]);
        use=regads(in->op[1]) | regads(in->op[2]);
    }
    else if (strcmp(op, "divw") == 0 && in->opnum >= 3) {
        def=regads(in->op[0]);
        use=regads(in->op[1]) | regads(in->op[2]);
    }
    else if (strcmp(op, "remw") == 0 && in->opnum >= 3) {
        def=regads(in->op[0]);
        use=regads(in->op[1]) | regads(in->op[2]);
    }
    in->useset=use;
    in->defset=def;
    in->is_branch=branch;
    in->ifgoto=jump;
    in->ifreturn=ret;
    in->ifcall=call;
    in->ifstore=store;
    in->deleted=false;
    in->liveout=0;
}

void build_blocks(){
    bool start_new = true;
    block_count = 0;
    for (int i = 0; i < line_count; i++) {
        if (instrs[i].label[0] != '\0') start_new = true;
        if (start_new) {
            blocks[block_count].start = i;
            blocks[block_count].end   = i;
            block_count++;
            start_new = false;
        } else {
            blocks[block_count-1].end = i;
        }
        Instr *in = &instrs[i];
        if (in->ifgoto || in->ifreturn || in->is_branch || in->ifcall)
            start_new = true;
        if (i+1 < line_count && instrs[i+1].label[0] != '\0')
            start_new = true;
    }
}

int find_block_by_label(const char *label) {
    for (int b = 0; b < block_count; b++) {
        Instr *first = &instrs[blocks[b].start];
        if (strcmp(first->label, label) == 0) return b;
    }
    return -1;
}

void compute_global_liveness() {
    int changed=1;
    while(changed){
        changed = 0;
        for (int b = block_count - 1; b >= 0; b--) {
            asmblock *blk = &blocks[b];
            __uint32_t new_out = 0;

            int last_i = blk->end;
            while (last_i >= blk->start && !instrs[last_i].is_instr) last_i--;
            Instr *last = (last_i >= blk->start) ? &instrs[last_i] : NULL;

            if (last) {
                if (last->ifreturn){
                }
                else if (last->ifgoto && last->opnum >= 1) {
                    int succ = find_block_by_label(last->op[0]);
                    if (succ >= 0) new_out = blocks[succ].livein;
                }
                else if (last->is_branch && last->opnum >= 2) {
                    if (b + 1 < block_count) new_out |= blocks[b+1].livein;
                    int succ = find_block_by_label(last->op[1]);
                    if (succ >= 0) new_out |= blocks[succ].livein;
                }
                else if (last->ifcall) {
                    if (b + 1 < block_count) new_out = blocks[b+1].livein;
                }
                else{
                    if (b + 1 < block_count) new_out = blocks[b+1].livein;
                }
            }
            else{
                if (b + 1 < block_count) new_out = blocks[b+1].livein;
            }

            if (new_out != blk->liveout) {
                blk->liveout = new_out;
                changed = 1;
            }

            __uint32_t live = new_out;
            for (int i = blk->end; i >= blk->start; i--) {
                if (instrs[i].is_instr && !instrs[i].deleted) {
                    instrs[i].liveout = live;
                    live = (live & ~instrs[i].defset) | instrs[i].useset;
                }
            }
            __uint32_t new_in = live;
            if (new_in != blk->livein) {
                blk->livein = new_in;
                changed = 1;
            }
        }
    }
}

bool reg_live_after(Instr *in,__uint32_t reg_mask){
    return (in->liveout & reg_mask) != 0;
}

void optimize_block(int b_idx) {
    asmblock *blk = &blocks[b_idx];
    if (strstr(instrs[blk->start].label, "Lepilogue")) return;

    int start = blk->start, end = blk->end;
    int *seq = malloc((end - start + 2) * sizeof(int));
    int seq_len = 0;
    for (int i = start; i <= end; i++) {
        if (instrs[i].is_instr && !instrs[i].deleted)
            seq[seq_len++] = i;
    }
    if (seq_len == 0) { free(seq); return; }

    for (int idx = 0; idx < seq_len; idx++) {
        int i = seq[idx];
        Instr *in = &instrs[i];
        if (in->deleted) continue;

        if (strcmp(in->opcode, "mv") == 0 && in->opnum >= 2 &&
            strcmp(in->op[0], in->op[1]) == 0)
        {
            in->deleted = true;
            continue;
        }

        if (idx + 1 >= seq_len) continue;
        int ni = seq[idx + 1];
        Instr *next = &instrs[ni];
        if (next->deleted) continue;

        if (strcmp(in->opcode, "addiw") == 0 && in->opnum >= 3 &&
            strcmp(next->opcode, "mv") == 0 && next->opnum >= 2 &&
            regads(next->op[1]) == in->defset)
        {
            if (!reg_live_after(next, in->defset)) {
                char new_text[MAX_LINE_LEN];
                snprintf(new_text, MAX_LINE_LEN, "\taddiw %s, %s, %s\n",
                         next->op[0], in->op[1], in->op[2]);
                free(in->text);
                in->text = strdup(new_text);
                strcpy(in->op[0], next->op[0]);
                in->defset = regads(next->op[0]);
                in->useset = regads(in->op[1]);
                next->deleted = true;
            }
        }

        if (strcmp(in->opcode, "mv") == 0 && in->opnum >= 2 &&
            strcmp(next->opcode, "mv") == 0 && next->opnum >= 2 &&
            regads(next->op[1]) == in->defset)
        {
            if (!reg_live_after(next, in->defset)) {
                char new_text[MAX_LINE_LEN];
                snprintf(new_text, MAX_LINE_LEN, "\tmv %s, %s\n",
                         next->op[0], in->op[1]);
                free(next->text);
                next->text = strdup(new_text);
                strcpy(next->op[1], in->op[1]);
                next->defset = regads(next->op[0]);
                next->useset = regads(in->op[1]);
                in->deleted = true;
            }
        }

        if (strcmp(in->opcode, "li") == 0 && in->opnum >= 2 &&
            strcmp(in->op[1], "0") == 0 &&
            strcmp(next->opcode, "subw") == 0 && next->opnum >= 3 &&
            regads(next->op[2]) == in->defset)
        {
            if (!reg_live_after(next, in->defset)) {
                char new_text[MAX_LINE_LEN];
                snprintf(new_text, MAX_LINE_LEN, "\taddiw %s, %s, 0\n",
                         next->op[0], next->op[1]);
                free(next->text);
                next->text = strdup(new_text);
                strcpy(next->opcode, "addiw");
                next->defset = regads(next->op[0]);
                next->useset = regads(next->op[1]);
                in->deleted = true;
            }
        }

        if (idx + 2 < seq_len) {
            int mid_i = seq[idx + 1];
            int far_i = seq[idx + 2];
            Instr *mid = &instrs[mid_i];
            Instr *far = &instrs[far_i];
            if (mid->deleted || far->deleted) continue;

            if (strcmp(in->opcode, "addiw") == 0 && in->opnum >= 3 &&
                strcmp(far->opcode, "mv") == 0 && far->opnum >= 2 &&
                regads(far->op[1]) == in->defset)
            {
                __uint32_t rd_mask = in->defset;
                __uint32_t rs_mask = regads(in->op[1]);
                if ((mid->useset & rd_mask) == 0 && (mid->defset & rd_mask) == 0 &&
                    (mid->defset & rs_mask) == 0 &&
                    !reg_live_after(far, rd_mask))
                {
                    char new_text[MAX_LINE_LEN];
                    snprintf(new_text, MAX_LINE_LEN, "\taddiw %s, %s, %s\n",
                             far->op[0], in->op[1], in->op[2]);
                    free(in->text);
                    in->text = strdup(new_text);
                    strcpy(in->op[0], far->op[0]);
                    in->defset = regads(far->op[0]);
                    in->useset = regads(in->op[1]);
                    far->deleted = true;
                }
            }

            if (strcmp(in->opcode, "mv") == 0 && in->opnum >= 2 &&
                strcmp(far->opcode, "mv") == 0 && far->opnum >= 2 &&
                regads(far->op[1]) == in->defset)
            {
                __uint32_t rd_mask = in->defset;
                __uint32_t rs_mask = regads(in->op[1]);
                if ((mid->useset & rd_mask) == 0 && (mid->defset & rd_mask) == 0 &&
                    (mid->defset & rs_mask) == 0 &&
                    !reg_live_after(far, rd_mask))
                {
                    char new_text[MAX_LINE_LEN];
                    snprintf(new_text, MAX_LINE_LEN, "\tmv %s, %s\n",
                             far->op[0], in->op[1]);
                    free(far->text);
                    far->text = strdup(new_text);
                    strcpy(far->op[1], in->op[1]);
                    far->defset = regads(far->op[0]);
                    far->useset = regads(in->op[1]);
                    in->deleted = true;
                }
            }

            if (strcmp(in->opcode, "li") == 0 && in->opnum >= 2 &&
                strcmp(in->op[1], "0") == 0 &&
                strcmp(far->opcode, "subw") == 0 && far->opnum >= 3 &&
                regads(far->op[2]) == in->defset)
            {
                __uint32_t rd_mask = in->defset;
                __uint32_t rc_mask = regads(far->op[1]);
                if ((mid->useset & rd_mask) == 0 && (mid->defset & rd_mask) == 0 &&
                    (mid->defset & rc_mask) == 0 && 
                    !reg_live_after(far, rd_mask))
                {
                    char new_text[MAX_LINE_LEN];
                    snprintf(new_text, MAX_LINE_LEN, "\taddiw %s, %s, 0\n",
                             far->op[0], far->op[1]);
                    free(far->text);
                    far->text = strdup(new_text);
                    strcpy(far->opcode, "addiw");
                    far->defset = regads(far->op[0]);
                    far->useset = regads(far->op[1]);
                    in->deleted = true;
                }
            }
        }
    }

    bool has_mem_write = false;
    for (int i = start; i <= end; i++) {
        if (instrs[i].is_instr && !instrs[i].deleted) {
            if (instrs[i].ifstore || instrs[i].ifcall) {
                has_mem_write = true;
                break;
            }
        }
    }
    if (!has_mem_write) {
        #define MAX_AVAIL_LOADS 8
        struct {
            int instr_idx;    
            __uint32_t rs_mask;   
            int offset;        
            __uint32_t rd_mask;  
        } avail[MAX_AVAIL_LOADS];
        int avail_cnt = 0;
        for (int i = 0; i < seq_len; i++) {
            int idx = seq[i];
            Instr *in = &instrs[idx];
            if (in->deleted) continue;
            __uint32_t def = in->defset;
            if (def != 0) {
                int w = 0;
                for (int j = 0; j < avail_cnt; j++) {
                    if ((def & avail[j].rs_mask) == 0 &&
                        (def & avail[j].rd_mask) == 0) {
                        avail[w++] = avail[j];
                    }
                }
                avail_cnt = w;
            }
            if (strcmp(in->opcode, "lw") == 0 && in->opnum >= 2) {
                char rs[16];
                int off;
                if (sscanf(in->op[1], "%d(%15[^)])", &off, rs) == 2) {
                    __uint32_t rs_mask = regads(rs);
                    __uint32_t rd_mask = in->defset;
                    // 查找可用的相同地址加载
                    int found = -1;
                    for (int j = 0; j < avail_cnt; j++) {
                        if (avail[j].rs_mask == rs_mask &&
                            avail[j].offset == off) {
                            found = j;
                            break;
                        }
                    }
                    if (found >= 0) {
                        Instr *prev = &instrs[avail[found].instr_idx];
                        if (!prev->deleted) {
                            char *prev_rd = prev->op[0];
                            char *cur_rd  = in->op[0];
                            if (strcmp(prev_rd, cur_rd) == 0) {
                                // 相同目标寄存器，直接删除冗余加载
                                in->deleted = true;
                            } else {
                                // 替换为 mv 指令
                                char new_text[MAX_LINE_LEN];
                                snprintf(new_text, MAX_LINE_LEN,
                                         "\tmv %s, %s\n", cur_rd, prev_rd);
                                free(in->text);
                                in->text = strdup(new_text);
                                strcpy(in->opcode, "mv");
                                in->opnum = 2;
                                strcpy(in->op[0], cur_rd);
                                strcpy(in->op[1], prev_rd);
                                in->useset = regads(prev_rd);
                                in->defset = regads(cur_rd);
                                in->is_branch = false;
                                in->ifgoto = false;
                                in->ifcall = false;
                                in->ifstore = false;
                            }
                        }
                        // 无论何种情况，当前指令都不再是有效的load，不加入可用表
                        continue;
                    }
                    // 未命中，将当前加载加入可用表
                    if (avail_cnt < MAX_AVAIL_LOADS) {
                        avail[avail_cnt].instr_idx = idx;
                        avail[avail_cnt].rs_mask   = rs_mask;
                        avail[avail_cnt].offset    = off;
                        avail[avail_cnt].rd_mask   = rd_mask;
                        avail_cnt++;
                    }
                }
            }
        }
    }

    free(seq);
}

static void remove_redundant_jumps() {
    for (int i = 0; i < line_count - 1; i++) {
        Instr *in = &instrs[i];
        if (in->deleted || !in->is_instr || !in->ifgoto) continue;
        Instr *next = &instrs[i+1];
        if (next->label[0] != '\0' && strcmp(in->op[0], next->label) == 0)
            in->deleted = true;
    }
}

static void write_output(FILE *out) {
    for (int i = 0; i < line_count; i++) {
        Instr *in = &instrs[i];
        if (in->deleted) continue;
        if (in->is_instr && in->text[0] != '\0') {
            if (in->text[strlen(in->text)-1] != '\n')
                fprintf(out, "%s\n", in->text);
            else
                fprintf(out, "%s", in->text);
        } else {
            fprintf(out, "%s", lines[i]);
        }
    }
}

static void cleanup() {
    for (int i = 0; i < line_count; i++) free(lines[i]);
    free(lines);
    for (int i = 0; i < line_count; i++) free(instrs[i].text);
    free(instrs);
    free(blocks);
}

void peephole_optimize(const char *input, const char *output) {
    FILE *fin = fopen(input, "r");
    if (!fin) return;
    lines = malloc(MAX_LINES * sizeof(char*));
    line_count = 0;
    char buf[MAX_LINE_LEN];
    while (fgets(buf, MAX_LINE_LEN, fin)) {
        lines[line_count] = strdup(buf);
        line_count++;
    }
    fclose(fin);
    instrs=calloc(line_count, sizeof(Instr));
    for(int i=0; i < line_count; i++) parse_line(i);
    blocks=malloc(MAX_BLOCKS*sizeof(asmblock));
    build_blocks();
    compute_global_liveness();
    for (int b = 0; b < block_count; b++) optimize_block(b);
    remove_redundant_jumps();
    FILE *fout = fopen(output, "w");
    if (fout) { write_output(fout); fclose(fout); }
    cleanup();
}