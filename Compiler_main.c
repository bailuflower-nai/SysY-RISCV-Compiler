#include "Basic_datastructure.h"

Sourcefile sourcefile;
int sourcefilepos;
int sourcefileline;//主函数到Lexer的全局变量define
Token *tokenfile;//为了传给parser的lexer解析过后的tokenfile，设计成全局变量
int tokencount;
int tokenfilepos;
ASTNode *ASTfile;
extern Symbolset symbolset;
extern Tacset tacset;
extern Roughbb roughbb;

bool op_flag;

extern Token* Lexer(int *tokencount);
extern ASTNode *Parser();
extern void Semantic(ASTNode *ASTfile);;
extern void Generate_tac(ASTNode *ASTfile);
extern void Generate_cfg();

extern void ASM(FILE* file);
extern void peephole_optimize(const char *input_file, const char *output_file);

const char* tokenTypeName(TokenType t);
void printAST(ASTNode *head,int index);
bool notsys(char *temp);
char* printirtype(IRop irop);
void printiropd(IRoperand temp);
void print_all_cfgs();

static void print_usage(const char *prog){
    fprintf(stderr,
        "Usage: %s [-S] <input.sy> -o <output.s> [-O1] [--dump-ir]\n"
        "Options:\n"
        "  -S         Emit RISC-V 64 assembly (default behavior)\n"
        "  -o <file>  Specify output assembly file path\n"
        "  -O1        Enable SSA middle-end & backend optimizations\n"
        "  --dump-ir  Print final TAC IR and CFG to stdout\n"
        "  -h, --help Show this help message\n",
        prog);
}

int main(int argc,char *argv[]){
    char *startfile=NULL;
    char *endfile=NULL;
    bool dump_ir=false;
    op_flag=false;
    for(int i=1;i<argc;i++){
        if(!strcmp(argv[i],"-S"));
        else if(!strcmp(argv[i],"-h") || !strcmp(argv[i],"--help")){
            print_usage(argv[0]);
            return 0;
        }
        else if(!strcmp(argv[i],"-o")){//下一个是endfile文件名，不是startfile
            if(i+1<argc)endfile=argv[++i];
            else{
                fprintf(stderr,"Error: missing output file after -o\n");
                return 1;
            }
        }
        else if(!strcmp(argv[i],"-O1")){
            op_flag=true;
        }
        else if(!strcmp(argv[i],"--dump-ir")){
            dump_ir=true;
        }
        else{
            if(startfile==NULL)startfile=argv[i];
            else{
                fprintf(stderr,"Error: unexpected extra input file '%s'\n",argv[i]);
                return 1;
            }
        }
    }

    if(startfile==NULL || endfile==NULL){
        print_usage(argv[0]);
        return 1;
    }

    FILE *fp=fopen(startfile,"r");
    if(!fp){
        perror("Failed to open input file");
        return 1;
    }

    fseek(fp,0,SEEK_END);//定位，文件结尾
    long fsize=ftell(fp);//计算文件大小，分配空间
    fseek(fp,0,SEEK_SET);//定位 文件开头，回到开头

    char *buffer=(char*)malloc(fsize+1);//多余的用以存储"\0"
    if(!buffer){
        fclose(fp);
        fprintf(stderr,"Memory allocation failed\n");
        return 1;
    }

    size_t nread=fread(buffer,1,fsize,fp);
    buffer[nread]='\0';
    fclose(fp);

    sourcefile.charfile=buffer;
    sourcefile.length=fsize;//ascii表示下的字符个数
    sourcefilepos=0;
    sourcefileline=1;//全局变量初始化

    tokencount=0;
    tokenfile=Lexer(&tokencount);
    // printf("Total tokens:%d\n",tokencount);
    // for(int i=0;i<tokencount;i++){
    //     printf("Line %-3d | type: %-15s | Lexeme: \"%s\"\n",
    //     tokenfile[i].line,
    //     tokenTypeName(tokenfile[i].chartype),
    //     tokenfile[i].lexeme);
    // }
    free(buffer);

    tokenfilepos=0;
    ASTfile=Parser();
    //printAST(ASTfile,0);
    Semantic(ASTfile);   
    Generate_tac(ASTfile);
    Generate_cfg();

    FILE *file=fopen(endfile,"w");
    if(!file){
        perror("Failed to open output file");
        return 1;
    }

    ASM(file);
    fclose(file);
    if(op_flag)peephole_optimize(endfile,endfile);
    

    // printAST(ASTfile,0);
    // printf("symbolset's used ads:%-3d | symbolset's volume:%-3d\n",symbolset.varsize,symbolset.symbolsize);
    // for(int i=0;i<symbolset.symbolsize;i++){
    //     if(!symbolset.ifused[i])continue;
    //     printf("ads:%d  ",i);
    //     if(symbolset.sets[i].type.ifvar){
    //         printf("%s",symbolset.sets[i].type.ifconst?"const  ":"");
    //         if(symbolset.sets[i].type.ifconst && symbolset.sets[i].type.base==Sint)printf("%d",symbolset.sets[i].infor.var.constint);
    //         if(symbolset.sets[i].type.ifconst && symbolset.sets[i].type.base==Sfloat)printf("%f",symbolset.sets[i].infor.var.constfloat);
    //         printf("type:%s  ",symbolset.sets[i].type.base==Sint?"int":"float");
    //         printf("varname:%s  ",symbolset.sets[i].symname);
    //         printf("localidx:%d   ",symbolset.sets[i].infor.var.localid);
    //         printf("vn:%d   ",symbolset.sets[i].vn);
    //         if(symbolset.sets[i].type.ndim){
    //             printf("is array,dimlist: ");
    //             int j=0;
    //             while(j<symbolset.sets[i].type.ndim)printf("%d ",symbolset.sets[i].type.dim[j++]);
    //         }
    //     }
    //     else{
    //         printf("type:%s  ",symbolset.sets[i].type.base==Sint?"int":(symbolset.sets[i].type.base==Sfloat?"float":"void"));
    //         printf("funcname:%s  ",symbolset.sets[i].symname);
    //         printf("localvar:%d   ",symbolset.sets[i].infor.func.localnum);
    //         if(symbolset.sets[i].type.nfparam && notsys(symbolset.sets[i].symname)){
    //             printf("fparamlist: ");
    //             int j=0;
    //             while(j<symbolset.sets[i].type.nfparam){
    //                 int ads=symbolset.sets[i].infor.func.fparamset[j++];
    //                 printf("%s ",symbolset.sets[ads].symname);
    //             }
    //         }
    //         else printf("no fparamlist");
    //     }
    //     printf("\n");
    // }
    // printf("IRcondnum:%d  IRcondsetvolume:%d \n",tacset.codenum,tacset.tacsize);

    if(dump_ir){
        for(int i=0;i<tacset.codenum;i++){
            printf("code [%d]: ",i);
            printf("%s  ",printirtype(tacset.taccode[i].irop));
            printiropd(tacset.taccode[i].opd1);
            printiropd(tacset.taccode[i].opd2);
            printiropd(tacset.taccode[i].rst);
            printf("\n");
        }

        print_all_cfgs();
    }

    for(int i=0;i<tokencount;i++){
        free(tokenfile[i].lexeme);
    }
    free(tokenfile);
    return 0;

}

const char* tokenTypeName(TokenType t){
    switch(t){
        case Lint: return "int";
        case Lfloat: return "float";
        case Lconst: return "const";
        case Lvoid: return "void";
        case Lif: return "if";
        case Lelse: return "else";
        case Lwhile: return "while";
        case Lbreak: return "break";
        case Lcontinue: return "continue";
        case Lreturn: return "return";
        case Lident: return "ident";
        case Lplus: return "+";
        case Lminus: return "-";
        case Lmultiply: return "*";
        case Ldivide: return "/";
        case Lmodulo: return "%";
        case Lassign: return "=";
        case Lequal: return "==";
        case Lnequal: return "!=";
        case Lless: return "<";
        case Lmore: return ">";
        case Llequal: return "<=";
        case Lmequal: return ">=";
        case Lnot: return "!";
        case Land: return "&&";
        case Lor: return "||";
        case Lsemincolon: return ";";
        case Lcomma: return ",";
        case Llparent: return "(";
        case Lrparent: return ")";
        case Llbracket: return "[";
        case Lrbracket: return "]";
        case Llbrace: return "{";
        case Lrbrace: return "}";
        case Lintlit: return "int_literal";
        case Lfloatlit: return "float_literal";
        case Lstrlit: return "string_literal";
        case Leof: return "EOF";
        case Lerror: return "ERROR";
        default: return "UNKNOWN";
    }
}

//ast树打印函数，做测试用
void blankPrint(int index){
    for(int i=0;i<index;i++)printf(" ");
}

void printAST(ASTNode *head,int index){
    if(!head)return;
    blankPrint(index);
//先打印每个节点struct自带的信息，不涉及子节点
    switch(head->nodetype){
        case Compunit:
        printf("Compunit\n");break;
        case Declstmt:
        printf("Declstmt %s %s\n",
        head->nodedata.declstmt.ifconst?"[const]":"",
        head->nodedata.declstmt.vartype
        );
        break;
        case Decl:
        printf("Decl\n");
        printf("varname:%s",head->nodedata.decl.varname);
        if(head->nodedata.decl.dim)printf(" [it is array] ");
        if(head->nodedata.decl.init)printf(" [it is inited] ");
        printf("\n");
        break;
        case Funcdef:
        printf("Funcdef %s %s\n",
        head->nodedata.funcdef.functype,
        head->nodedata.funcdef.funcname
        );
        break;
        case Funcfparam:
        printf("Funcfparam\n");break;
        case Block:
        printf("Block\n");break;
        case Funcall:
        printf("Funcall\n");break;
        case Lval:
        printf("Lval %s",head->nodedata.lval.lvalname);
        if(head->nodedata.lval.dim)printf(" [it is array] ");
        printf("\n");
        break;
        case Arraysub:
        printf("Arraysub\n");break;
        case Initlist:
        printf("Initlist\n");break;
        case Stmt:
        printf("Stmt\n");break;
        case Ifstmt:
        printf("Ifstmt\n");break;
        case Whilestmt:
        printf("Whilestmt\n");break;
        case Returnstmt:
        printf("Returnstmt");
        if(head->child)printf(" [it has returnstmt] ");
        printf("\n");
        break;
        case Breakstmt:
        printf("Breakstmt\n");break;
        case Continuestmt:
        printf("Continuestmt\n");break;
        case Primaryexp:
        printf("Primaryexp\n");break;
        case Exp:
        printf("Exp\n");break;
        case Unaryexp:
        printf("Unaryexp op=%s\n",head->nodedata.unaryexp.op);
        printf("type:%s\n",head->semtype.base==Sint?"int":head->semtype.base==Sfloat?"float":"void");
        break;
        case Addexp:
        printf("Addexp op=%s\n",head->nodedata.addexp.op);
        printf("type:%s\n",head->semtype.base==Sint?"int":head->semtype.base==Sfloat?"float":"void");
        break;
        case Multexp:
        printf("Multexp op=%s\n",head->nodedata.multexp.op);
        printf("type:%s\n",head->semtype.base==Sint?"int":head->semtype.base==Sfloat?"float":"void");
        break;
        case Eqexp:
        printf("Eqexp op=%s\n",head->nodedata.eqexp.op);
        printf("type:%s\n",head->semtype.base==Sint?"int":head->semtype.base==Sfloat?"float":"void");
        break;
        case Relexp:
        printf("Relexp op=%s\n",head->nodedata.relexp.op);
        printf("type:%s\n",head->semtype.base==Sint?"int":head->semtype.base==Sfloat?"float":"void");
        break;
        case Assignexp:
        printf("Assignexp\n");
        printf("type:%s\n",head->semtype.base==Sint?"int":head->semtype.base==Sfloat?"float":"void");
        break;
        case Condexp:
        printf("Condexp\n");
        printf("type:%s\n",head->semtype.base==Sint?"int":head->semtype.base==Sfloat?"float":"void");
        break;
        case Lorexp:
        printf("Lorexp op=%s\n",head->nodedata.lorexp.op);
        printf("type:%s\n",head->semtype.base==Sint?"int":head->semtype.base==Sfloat?"float":"void");
        break;
        case Landexp:
        printf("Landexp op=%s\n",head->nodedata.landexp.op);
        printf("type:%s\n",head->semtype.base==Sint?"int":head->semtype.base==Sfloat?"float":"void");
        break;
        case Intlit:
        printf("Intlit %d\n",head->nodedata.intlit.constint);break;
        case Floatlit:
        printf("Floatlit %f\n",head->nodedata.floatlit.constfloat);break;
        case Stringlit:
        printf("Stringlit %s\n",head->nodedata.stringlit.stringlit);break;
        default:
        printf("Error\n");break;
    }
//接下来对每个节点的子节点进行递归，child节点，struct包含的节点
    if(head->nodetype==Compunit || head->nodetype==Declstmt || head->nodetype==Stmt || head->nodetype==Block
    || head->nodetype==Initlist || head->nodetype==Funcfparam){
        ASTNode *temp=head->child;
        while(temp){
            printAST(temp,index+1);
            temp=temp->bro;
        }
    }
    if(head->nodetype==Returnstmt){
        if(head->child){
            printAST(head->child,index+1);
        }
    }
    if(head->nodetype==Lval){
        printf("linked,type:%s  ads:%d\n",(head->semtype.base==Sint?"int":(head->semtype.base==Sfloat?"float":"void")),head->nodedata.lval.definition);
        ASTNode *temp=head->nodedata.lval.dim;
        while(temp){
            blankPrint(index);
            printf("subexp:\n");
            printAST(temp,index+1);
            temp=temp->bro;
        }
    }
    if(head->nodetype==Decl){
        ASTNode *temp=head->nodedata.decl.dim;
        while(temp){
            blankPrint(index);
            printf("subexp:\n");
            printAST(temp,index+1);
            temp=temp->bro;
        }
        printAST(head->nodedata.decl.init,index+1);
    }
    if(head->nodetype==Funcdef){
        printAST(head->nodedata.funcdef.fparam,index+1);
        if(head->child)printAST(head->child,index+1);
    }
    if(head->nodetype==Funcall){
        ASTNode *temp=head->nodedata.funcall.funcname;
        blankPrint(index);
        printf("funcname:\n");
        printAST(temp,index+1);
        if(head->child){
            blankPrint(index);
            printf("argumentlist:\n");
        }
        temp=head->child;
        while(temp){
            printAST(temp,index+1);
            temp=temp->bro;
        }
    }
    if(head->nodetype==Ifstmt){
        if(head->nodedata.ifstmt.condexp){
            blankPrint(index);
            printf("condexp:\n");
            printAST(head->nodedata.ifstmt.condexp,index+1);
        }
        if(head->nodedata.ifstmt.ifblock){
            blankPrint(index);
            printf("ifblock:\n");
            printAST(head->nodedata.ifstmt.ifblock,index+1);
        }
        if(head->nodedata.ifstmt.elseblock){
            blankPrint(index);
            printf("elseblock:\n");
            printAST(head->nodedata.ifstmt.elseblock,index+1);
        }
    }
    if(head->nodetype==Whilestmt){
        if(head->nodedata.whilestmt.condexp){
            blankPrint(index);
            printf("condexp:\n");
            printAST(head->nodedata.whilestmt.condexp,index+1);
        }
        if(head->nodedata.whilestmt.whileblock){
            blankPrint(index);
            printf("whileblock:\n");
            printAST(head->nodedata.whilestmt.whileblock,index+1);
        }
    }
    if(head->nodetype==Assignexp){
        if(head->nodedata.assignexp.lval){
            blankPrint(index);
            printf("lval:\n");
            printAST(head->nodedata.assignexp.lval,index+1);
        }
        if(head->nodedata.assignexp.rval){
            blankPrint(index);
            printf("rval:\n");
            printAST(head->nodedata.assignexp.rval,index+1);
        }
    }
    if(head->nodetype==Unaryexp){
        if(head->child){
            blankPrint(index);
            printf("operand:\n");
            printAST(head->child,index+1);
        }
    }
    if(head->nodetype==Addexp || head->nodetype==Multexp || head->nodetype==Eqexp || head->nodetype==Relexp ||
    head->nodetype==Lorexp || head->nodetype==Landexp){
        ASTNode *templeft=NULL,*tempright=NULL;
        switch(head->nodetype){
            case Addexp:
            templeft=head->nodedata.addexp.lexp;
            tempright=head->nodedata.addexp.rexp;
            break;
            case Multexp:
            templeft=head->nodedata.multexp.lexp;
            tempright=head->nodedata.multexp.rexp;
            break;
            case Eqexp:
            templeft=head->nodedata.eqexp.lexp;
            tempright=head->nodedata.eqexp.rexp;
            break;
            case Relexp:
            templeft=head->nodedata.relexp.lexp;
            tempright=head->nodedata.relexp.rexp;
            break;
            case Lorexp:
            templeft=head->nodedata.lorexp.lexp;
            tempright=head->nodedata.lorexp.rexp;
            break;
            case Landexp:
            templeft=head->nodedata.landexp.lexp;
            tempright=head->nodedata.landexp.rexp;
            break;
            default:break;
        }
        if(templeft){
            blankPrint(index);
            printf("lexp:\n");
            printAST(templeft,index+1);
        }
        if(tempright){
            blankPrint(index);
            printf("rexp:\n");
            printAST(tempright,index+1);
        }
    }
    if(head->nodetype==Arraysub){
        if(head->child){
            printAST(head->child,index+1);
        }
    }
}

bool notsys(char *temp){
    if(!strcmp(temp,"getint") || !strcmp(temp,"getch") || !strcmp(temp,"getfloat") ||
    !strcmp(temp,"getarray") || !strcmp(temp,"getfarray") || !strcmp(temp,"putint") ||
    !strcmp(temp,"putch") || !strcmp(temp,"putfloat") || !strcmp(temp,"putarray") ||
    !strcmp(temp,"putfarray") || !strcmp(temp,"putf") || !strcmp(temp,"starttime") ||
    !strcmp(temp,"stoptime") || !strcmp(temp,"memset"))return false;
    else return true;
}

char* printirtype(IRop irop){
    switch(irop){
        case IRadd:return "add";
        case IRmul:return "mul";
        case IRdiv:return "div";
        case IRsub:return "sub";
        case IRmod:return "mod";
        case IRload:return "load";
        case IRstore:return "store";
        case IRads:return "addr";
        case IRequal:return "if equal";
        case IRnequal:return "if notequal";
        case IRless:return "if less than";
        case IRmore:return "if more than";
        case IRlequal:return "if less equal";
        case IRmequal:return "if more equal";
        case IRmov:return "mov";
        case IRgoto:return "goto";
        case IRbr:return "br";
        case IRcall:return "funcall";
        case IRreturn:return "return";
        case IRarg:return "set args";
        case IRparam:return "paramlist";
        case IRmemset:return "memset";
        default:return "";
    }
}

// void printiropd(IRoperand temp) {
//     char buf[25];
//     switch (temp.optype) {
//         case OPnull:snprintf(buf, sizeof(buf), "null");break;
//         case OPconstint:snprintf(buf, sizeof(buf), "%d", temp.data.constint);break;
//         case OPconstfloat:snprintf(buf, sizeof(buf), "%.8f", temp.data.constfloat);break;
//         case OPlabel:snprintf(buf, sizeof(buf), "label:%d", temp.data.labelads);break;
//         case OPreg:snprintf(buf, sizeof(buf), "reg:%%%d.v%d type:%s  ", temp.regid,temp.version,temp.data.regtype==regint?"int":temp.data.regtype==regfloat?"float":"void");break;
//         case OPvar:snprintf(buf, sizeof(buf), "%s.v%d", symbolset.sets[temp.data.symbolads].symname,temp.version);break;
//         default:snprintf(buf, sizeof(buf), "false");
//     }
//     printf("%-15s", buf);
// }

void printiropd(IRoperand temp) {
    char buf[28];
    switch (temp.optype) {
        case OPnull:snprintf(buf, sizeof(buf), "null");break;
        case OPconstint:snprintf(buf, sizeof(buf), "%d", temp.data.constint);break;
        case OPconstfloat:snprintf(buf, sizeof(buf), "%.8f", temp.data.constfloat);break;
        case OPlabel:snprintf(buf, sizeof(buf), "label:%d", temp.data.labelads);break;
        case OPreg:snprintf(buf, sizeof(buf), "reg:%%%d type:%s  ", temp.regid,temp.regtype==regint?"int":(temp.regtype==regfloat?"float":"void"));break;
        case OPvar:snprintf(buf, sizeof(buf), "%s", symbolset.sets[temp.data.symbolads].symname);break;
        default:snprintf(buf, sizeof(buf), "false");
    }
    printf("%-15s", buf);
}

void print_block(Bblock *blk, int id) {
    printf("Block %3d | start:%5d  end:%5d | label:%3d | succ:", 
           id, blk->startcode, blk->endcode, blk->blocklabel);
    for (int i = 0; i < blk->backnum; i++)
        printf(" %d", blk->back[i]);
    if (blk->backnum == 0) printf(" -"); 

    printf("  pred:");
    for (int i = 0; i < blk->frontnum; i++)
        printf(" %d", blk->front[i]);
    if (blk->frontnum == 0) printf(" -");

    printf("\n");
    for(int i=0;i<blk->phiset.phinum;i++){
        phi curphi=blk->phiset.phicode[i];
        printiropd(curphi.phiid);
        if(curphi.argset)for(int j=0;j<blk->frontnum;j++)printiropd(curphi.argset[j]);
        printf("\n");
    }
}

void print_cfg(CFG *cfg, const char *func_name) {
    printf("\nCFG of function '%s' (entry label %d) \n",
           func_name, cfg->funclabel);
    printf("Total blocks: %d\n", cfg->blocknum);
    for (int i = 0; i < cfg->blocknum; i++) {
        print_block(&cfg->bblock[i], i);
    }
}
void print_all_cfgs() {
    for (int i = 0; i < roughbb.funcnum; i++) {
        Symbol *func = roughbb.funcsymbolset[i];
        if (func->infor.func.funcfg) {
            print_cfg(func->infor.func.funcfg,func->symname);
        }
    }
}
