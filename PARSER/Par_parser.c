#define _POSIX_C_SOURCE 200809L//strdup
#include "Par_actions.h"

extern int tokenfilepos;
extern int tokencount;
extern Token *tokenfile;

ASTNode *parsecompunit();
ASTNode *parsedeclstmt();
ASTNode *parsedecl();
ASTNode *parsearraysub();
ASTNode *parseinitlist();
ASTNode *parsefuncdef();
ASTNode *parsefuncfparam();
ASTNode *parseblock();
ASTNode *parsestmt();
ASTNode *parseaddfrom(ASTNode *left);
ASTNode *parsefuncall();
ASTNode *parseifstmt();
ASTNode *parsewhilestmt();
ASTNode *parseexp();
ASTNode *Parser();
ASTNode *parseunaryexp();
ASTNode *parseprimaryexp();
ASTNode *parseaddexp();
ASTNode *parsemultexp();
ASTNode *parseeqexp();
ASTNode *parserelexp();
ASTNode *parsecondexp();
ASTNode *parselorexp();
ASTNode *parselandexp();
ASTNode *parseassignexp();
ASTNode *parseintlit();
ASTNode *parsefloatlit();
ASTNode *parsestringlit();
ASTNode *parselval();
ASTNode *parsereturnstmt();
ASTNode *parsebreakstmt();
ASTNode *parsecontinuestmt();
//                                             请明确不需要的符号的剔除机制！！！
static void error(char *msg,int errorline){
    fprintf(stderr,"Line %d : %s\n",errorline,msg);
}//错误的设置仅针对常见错误

ASTNode *parsecompunit(){
    ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    tempnode->nodetype=Compunit;
    tempnode->bro=NULL;
    tempnode->child=NULL;

    ASTNode *last=NULL;
    while(look()!=Leof){
        ASTNode *next;
        if(strcmp(matchfunc(),"error") && lookahead()==Lident && lookahead2()==Llparent){
            next=parsefuncdef();
        }
        else if(strcmp(matchdecl(),"error")){
            next=parsedeclstmt();
        }
        if(tempnode->child==NULL){
            tempnode->child=next;
            last=tempnode->child;
        }
        else{
            last->bro=next;
            last=next;
        }
    }
    return tempnode;
}

ASTNode *parsedeclstmt(){//这个结点本质上不是容器
    ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    tempnode->nodetype=Declstmt;
    tempnode->bro=NULL;
    tempnode->child=NULL;//初始化

    tempnode->nodedata.declstmt.ifconst=(look()==Lconst)?true:false;
    if(look()==Lconst)advance();

    tempnode->nodedata.declstmt.vartype=matchdecl();
    advance();//在match里还是不要做advance比较好
    char *tp=tempnode->nodedata.declstmt.vartype;
    if(!strcmp(tp,"void") || !strcmp(tp,"error")){
        error("wrong type in a decl",tokenfile[tokenfilepos].line);
        skip_until(Lsemincolon);
        tempnode->nodetype=Error;
        return tempnode;
    }
    tempnode->child=parsedecl();;
    ASTNode *last=tempnode->child;
    while(look()==Lcomma && lookahead()==Lident){//这里，在函数的声明时不适用
        advance();
        ASTNode *next=parsedecl();
        last->bro=next;
        last=next;
    }
    if(look()==Lcomma && (lookahead()==Lint || lookahead()==Lfloat))advance();//这是一个为函数形参声明设计的接口
    if(look()==Lsemincolon)advance();
    // else{
    //     error("lack of ; in the end of decl",tokenfile[tokenfilepos].line);
    //     skip_until(Lsemincolon);
    // }
    return tempnode;
}

ASTNode *parsedecl(){
    ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    tempnode->nodetype=Decl;
    tempnode->bro=NULL;
    tempnode->child=NULL;
    tempnode->nodedata.decl.dim=NULL;
    tempnode->nodedata.decl.init=NULL;
    if(look()==Lident)tempnode->nodedata.decl.varname=strdup(advance().lexeme);
    ASTNode *dimlast=NULL;
    while(look()==Llbracket){
        advance();
        ASTNode *next=parsearraysub();
        if(!tempnode->nodedata.decl.dim){
            tempnode->nodedata.decl.dim=next;
            dimlast=tempnode->nodedata.decl.dim;
        }
        else{
        dimlast->bro=next;
        dimlast=next;
        }
        advance();//吞掉]
    }

    if(look()==Lassign){
        advance();
        tempnode->nodedata.decl.init=parseinitlist();
    }
    return tempnode;
}

ASTNode *parsearraysub(){
    ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    tempnode->nodetype=Arraysub;
    tempnode->bro=NULL;
    tempnode->child=NULL;
    if(look()==Lrbracket)return tempnode;
    else{
        tempnode->child=parseexp();
        return tempnode;
    }
}

ASTNode *parseinitlist(){//注意针对数组的赋值会有{开头
    ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    tempnode->nodetype=Initlist;
    tempnode->bro=NULL;
    tempnode->child=NULL;
    
    if(look()!=Llbrace){
        tempnode->child=parseexp();
    }
    else{
        advance();
        ASTNode *last=NULL;
        while(look()!=Lrbrace){
            ASTNode *next;
            if(look()==Llbrace)next=parseinitlist();
            else if(look()==Lcomma)advance();
            else next=parseexp();
            if(!tempnode->child){
                tempnode->child=next;
                last=tempnode->child;
            }
            else{
                last->bro=next;
                last=next;
            }
        }
        advance();//吃掉}
    }

    return tempnode;
}

ASTNode *parsefuncdef(){
    ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    tempnode->nodetype=Funcdef;
    tempnode->bro=NULL;
    tempnode->child=NULL;

    tempnode->nodedata.funcdef.functype=matchfunc();
    advance();
    char *fp=tempnode->nodedata.funcdef.functype;
    if(!strcmp(fp,"error"))error("wrong type in a funcdef",tokenfile[tokenfilepos].line);//这里不要skip，不然后面的分析没法做

    if(look()==Lident)tempnode->nodedata.funcdef.funcname=strdup(advance().lexeme);
    if(look()==Llparent){//剔除()的工作在形参设置里做掉，因为可能会利用它们来控制循环
        tempnode->nodedata.funcdef.fparam=parsefuncfparam();
    }
    if(look()==Llbrace)tempnode->child=parseblock();
    return tempnode;
}

ASTNode *parsefuncfparam(){
    ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    tempnode->nodetype=Funcfparam;
    tempnode->bro=NULL;
    tempnode->child=NULL;
    
    if(look()==Llparent)advance();//剔除左括号
    ASTNode *last;
    while(look()!=Lrparent){
        if(look()==Lcomma){
            advance();
            continue;
        }
        ASTNode *next=parsedeclstmt();//接的是declstmt
        if(!tempnode->child){
            tempnode->child=next;
            last=tempnode->child;
        }
        else{
            last->bro=next;
            last=next;
        }
    }
    advance();//吃掉）
    return tempnode;
}

ASTNode *parseblock(){//注意{}是一直伴随着block的，即使只有一句
    ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    tempnode->nodetype=Block;
    tempnode->bro=NULL;
    tempnode->child=NULL;
    if(look()==Llbrace)advance();
    if(look()==Lrbrace){
        advance();
        return tempnode;//空语句块,不能返回NULL，不然语法树的遍历会出错！！！
    }
    ASTNode *last=NULL;
    while(look()!=Lrbrace){
        ASTNode *next;
        if(strcmp(matchdecl(),"error"))next=parsedeclstmt();
        else next=parsestmt();
        // if(next==NULL)continue;
        if(!tempnode->child){
            tempnode->child=next;
            last=tempnode->child;
        }
        else{
            last->bro=next;
            last=next;
        }
    }
    advance();
    return tempnode;
}

ASTNode *parsestmt(){
    if(look()==Lsemincolon){
        advance();//消费分号
        ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
        tempnode->nodetype=Stmt;
        tempnode->bro=NULL;
        tempnode->child=NULL;
        return tempnode;
    }
    if(look()==Llbrace)return parseblock();
    if(look()==Lif)return parseifstmt();
    if(look()==Lwhile)return parsewhilestmt();
    if(look()==Lbreak)return parsebreakstmt();
    if(look()==Lcontinue)return parsecontinuestmt();
    if(look()==Lreturn)return parsereturnstmt();
    if(look()==Lident){//手动赋值
        ASTNode *left=parselval();
        if(look()==Lassign){
            advance();
            ASTNode* right=parseexp();
            ASTNode *newnode=(ASTNode*)malloc(sizeof(ASTNode));
            newnode->nodetype=Assignexp;
            newnode->bro=NULL;
            newnode->child=NULL;
            newnode->nodedata.assignexp.lval=left;
            newnode->nodedata.assignexp.rval=right;
            if(look()==Lsemincolon)advance();
            return newnode;
        }
        else if(look()==Llparent){
            advance();
            ASTNode *last=NULL;
            ASTNode *newnode=(ASTNode*)malloc(sizeof(ASTNode));
            newnode->nodetype=Funcall;
            newnode->nodedata.funcall.funcname=left;
            newnode->bro=NULL;
            newnode->child=NULL;
            while(look()!=Lrparent){
                ASTNode *next=parseexp();
                if(newnode->child==NULL){
                    newnode->child=next;
                    last=newnode->child;
                }
                else{
                    last->bro=next;
                    last=next;
                }
               if(look()==Lcomma)advance(); 
            }
            advance();
            if(look()==Lsemincolon)advance();//陷阱，单独的函数调用，如果没有显式的{}，是不会消费；的
            return newnode;
        }
        else{
            ASTNode *tempnode=parseaddfrom(left);
            if(look()==Lsemincolon)advance();
            return tempnode;
        }
    }
    else{
        error("invalid stmt",tokenfile[tokenfilepos].line);
        skip_until(Lsemincolon);
        ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
        tempnode->bro=NULL;
        tempnode->child=NULL;
        tempnode->nodetype=Error;
        return tempnode;
    }
}

ASTNode *parseaddfrom(ASTNode *left){//注意函数调用的语句
    while(strcmp(matchopadd(),"error")){
        char *op=matchopadd();
        advance();
        ASTNode *right=parsemultexp();
        ASTNode *newnode=(ASTNode*)malloc(sizeof(ASTNode));
        newnode->nodetype=Addexp;
        newnode->bro=NULL;
        newnode->child=NULL;
        newnode->nodedata.addexp.lexp=left;
        newnode->nodedata.addexp.op=op;
        newnode->nodedata.addexp.rexp=right;
        left=newnode;
    }
    return left;
}//这个函数是为了表达式语句而生的

//关于函数的call，这部分包含在一元表达式，但单独设置节点
ASTNode *parsefuncall(){
    ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    tempnode->nodetype=Funcall;
    tempnode->bro=NULL;
    tempnode->child=NULL;

    tempnode->nodedata.funcall.funcname=parselval();
    advance();//剔除左括号
    ASTNode *last;
    while(look()!=Lrparent){
        ASTNode *next=parseexp();
        if(!tempnode->child){
            tempnode->child=next;
            last=tempnode->child;
        }
        else{
            last->bro=next;
            last=next;
        }
        if(look()==Lcomma)advance();
    }
    advance();//吃掉)

    return tempnode;
}

ASTNode *parseifstmt(){
    ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    tempnode->nodetype=Ifstmt;
    tempnode->bro=NULL;
    tempnode->child=NULL;
    tempnode->nodedata.ifstmt.condexp=NULL;
    tempnode->nodedata.ifstmt.elseblock=NULL;
    tempnode->nodedata.ifstmt.ifblock=NULL;

    if(look()==Lif)advance();
    if(look()==Llparent){
        advance();
        tempnode->nodedata.ifstmt.condexp=parsecondexp();
        advance();
    }
    else{ 
        error("lack of cond in a if-else stmt",tokenfile[tokenfilepos].line);
        skip_until(Llbrace);
    }
    if(look()!=Lsemincolon)tempnode->nodedata.ifstmt.ifblock=parsestmt();//不是空语句

    if(look()==Lelse){
        advance();
        tempnode->nodedata.ifstmt.elseblock=parsestmt();
    }

    return tempnode;
}

ASTNode *parsewhilestmt(){
    ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    tempnode->nodetype=Whilestmt;
    tempnode->bro=NULL;
    tempnode->child=NULL;
    tempnode->nodedata.whilestmt.condexp=NULL;
    tempnode->nodedata.whilestmt.whileblock=NULL;

    if(look()==Lwhile)advance();
    if(look()==Llparent){
        advance();
        tempnode->nodedata.whilestmt.condexp=parsecondexp();
        advance();
    }
    else{ 
        error("lack of cond in a while stmt",tokenfile[tokenfilepos].line);
        skip_until(Llbrace);
    }
    if(look()!=Lsemincolon)tempnode->nodedata.whilestmt.whileblock=parsestmt();//不是空语句(死循环)

    return tempnode;
}

ASTNode *parseexp(){//这个函数用作算术表达式的入口
    // ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    // tempnode->nodetype=Exp;
    // tempnode->bro=NULL;
    // tempnode->child=NULL;
    return parseaddexp();
}

ASTNode *parseunaryexp(){  //处理三种，正号，负号，非运算(仅出现在条件表达式中),这里的一元表达式仅处理函数调用和含单目运算符的
    if(look()==Lplus || look()==Lminus || look()==Lnot){
        ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
        tempnode->nodetype=Unaryexp;
        tempnode->bro=NULL;
        tempnode->child=NULL;
        tempnode->nodedata.unaryexp.op=NULL;
        tempnode->nodedata.unaryexp.op=strdup(advance().lexeme);
        tempnode->child=parseunaryexp();

        return tempnode;
    }
    return parseprimaryexp();
}

ASTNode *parseprimaryexp(){
    if(look()==Lident){
        if(lookahead()==Llparent){
            return parsefuncall();
        }
        else return parselval();
    }
    else if(look()==Lintlit)return parseintlit();
    else if(look()==Lfloatlit)return parsefloatlit();
    else if(look()==Llparent){
        advance();
        ASTNode *tempnode=parseexp();
        advance();
        return tempnode;
    }
    else{
        printf("%s",tokenfile[tokenfilepos].lexeme);
        error("invalid lval in exp",tokenfile[tokenfilepos].line);
        skip_until(Lsemincolon);
        ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
        tempnode->nodetype=Error;
        return tempnode;
    }
}
//文法中的一元表达式其实包含了字面量
ASTNode *parseaddexp(){

    ASTNode *leftnode=parsemultexp();

    while(strcmp(matchopadd(),"error")){
        char *op=matchopadd();
        advance();
        ASTNode *rightnode=parsemultexp();
        ASTNode *newnode=(ASTNode*)malloc(sizeof(ASTNode));
        newnode->nodetype=Addexp;
        newnode->bro=NULL;
        newnode->child=NULL;
        newnode->nodedata.addexp.lexp=leftnode;
        newnode->nodedata.addexp.op=op;
        newnode->nodedata.addexp.rexp=rightnode;
        leftnode=newnode;
    }
    return leftnode;
}

ASTNode *parsemultexp(){
    ASTNode *leftnode=parseunaryexp();
    
    while(strcmp(matchopmult(),"error")){
        char *op=matchopmult();
        advance();
        ASTNode *rightnode=parseunaryexp();
        ASTNode *newnode=(ASTNode*)malloc(sizeof(ASTNode));
        newnode->nodetype=Multexp;
        newnode->bro=NULL;
        newnode->child=NULL;
        newnode->nodedata.multexp.lexp=leftnode;
        newnode->nodedata.multexp.op=op;
        newnode->nodedata.multexp.rexp=rightnode;
        leftnode=newnode;
    }
    return leftnode;
}

ASTNode *parseeqexp(){
    ASTNode *leftnode=parserelexp();
    
    while(strcmp(matchopeq(),"error")){
        char *op=matchopeq();
        advance();
        ASTNode *rightnode=parserelexp();
        ASTNode *newnode=(ASTNode*)malloc(sizeof(ASTNode));
        newnode->nodetype=Eqexp;
        newnode->bro=NULL;
        newnode->child=NULL;
        newnode->nodedata.eqexp.lexp=leftnode;
        newnode->nodedata.eqexp.op=op;
        newnode->nodedata.eqexp.rexp=rightnode;
        leftnode=newnode;
    }
    return leftnode;
}

ASTNode *parserelexp(){//进入relexp的条件式look和lookahead符合文法
    ASTNode *leftnode=parseaddexp();
    
    while(strcmp(matchoprel(),"error")){
        char *op=matchoprel();
        advance();
        ASTNode *rightnode=parseaddexp();
        ASTNode *newnode=(ASTNode*)malloc(sizeof(ASTNode));
        newnode->nodetype=Relexp;
        newnode->bro=NULL;
        newnode->child=NULL;
        newnode->nodedata.relexp.lexp=leftnode;
        newnode->nodedata.relexp.op=op;
        newnode->nodedata.relexp.rexp=rightnode;
        leftnode=newnode;
    }
    return leftnode;
}

ASTNode *parsecondexp(){//这个函数用作条件表达式的入口
    // ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    // tempnode->nodetype=Condexp;
    // tempnode->bro=NULL;
    // tempnode->child=NULL;
    return parselorexp();
}

ASTNode *parselorexp(){
    ASTNode *leftnode=parselandexp();
    
    while(look()==Lor){
        char *op="||";
        advance();
        ASTNode *rightnode=parselandexp();
        ASTNode *newnode=(ASTNode*)malloc(sizeof(ASTNode));
        newnode->nodetype=Lorexp;
        newnode->nodedata.lorexp.lexp=leftnode;
        newnode->nodedata.lorexp.op=op;
        newnode->nodedata.lorexp.rexp=rightnode;
        leftnode=newnode;
    }
    return leftnode;
}

ASTNode *parselandexp(){
    ASTNode *leftnode=parseeqexp();
    
    while(look()==Land){
        char *op="&&";
        advance();
        ASTNode *rightnode=parseeqexp();
        ASTNode *newnode=(ASTNode*)malloc(sizeof(ASTNode));
        newnode->nodetype=Landexp;
        newnode->bro=NULL;
        newnode->child=NULL;
        newnode->nodedata.landexp.lexp=leftnode;
        newnode->nodedata.landexp.op=op;
        newnode->nodedata.landexp.rexp=rightnode;
        leftnode=newnode;
    }
    return leftnode;
}

ASTNode *parseassignexp(){
    ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    tempnode->nodetype=Assignexp;
    tempnode->bro=NULL;
    tempnode->child=NULL;
    tempnode->nodedata.assignexp.lval=NULL;
    tempnode->nodedata.assignexp.rval=NULL;

    if(look()==Lident)tempnode->nodedata.assignexp.lval=parselval();
    if(look()==Lassign)advance();
    tempnode->nodedata.assignexp.rval=parseexp();
    if(look()==Lsemincolon)advance();
    return tempnode;
}
//                                                          叶子结点，存放字面量和ident名字
ASTNode *parseintlit(){//
    ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    tempnode->nodetype=Intlit;
    tempnode->bro=NULL;
    tempnode->child=NULL;

    char *endptr;
    tempnode->nodedata.intlit.constint=strtoul(advance().lexeme,&endptr,10);

    return tempnode;
}

ASTNode *parsefloatlit(){//
    ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    tempnode->nodetype=Floatlit;
    tempnode->bro=NULL;
    tempnode->child=NULL;

    char *endptr;
    tempnode->nodedata.floatlit.constfloat=strtod(advance().lexeme,&endptr);

    return tempnode;
}

ASTNode *parsestringlit(){//
    ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    tempnode->nodetype=Stringlit;
    tempnode->bro=NULL;
    tempnode->child=NULL;

    tempnode->nodedata.stringlit.stringlit=strdup(advance().lexeme);

    return tempnode;
}

ASTNode *parselval(){//
    ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    tempnode->nodetype=Lval;
    tempnode->bro=NULL;
    tempnode->child=NULL;
    tempnode->nodedata.lval.dim=NULL;

    tempnode->nodedata.lval.lvalname=strdup(advance().lexeme);
    ASTNode *last=NULL;
    while(look()==Llbracket){
        advance();
        if(look()==Lrbracket)continue;
        ASTNode *next=parseexp();
        if(!tempnode->nodedata.lval.dim){
            tempnode->nodedata.lval.dim=next;
            last=tempnode->nodedata.lval.dim;
        }
        else{
            last->bro=next;
            last=next;
        }
        advance();//吃掉],这是在识别数组
    }
    return tempnode;
}
//                                                                这三个节点nodetype存储有效信息
ASTNode *parsereturnstmt(){
    ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    tempnode->nodetype=Returnstmt;
    tempnode->bro=NULL;
    tempnode->child=NULL;
    advance();

    if(look()!=Lsemincolon)tempnode->child=parseexp();
    skip_until(Lsemincolon);
    advance();

    return tempnode;
}

ASTNode *parsebreakstmt(){
    ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    tempnode->nodetype=Breakstmt;
    tempnode->bro=NULL;
    tempnode->child=NULL;
    advance();
    if(look()==Lsemincolon)advance();
    return tempnode;
}

ASTNode *parsecontinuestmt(){
    ASTNode *tempnode=(ASTNode*)malloc(sizeof(ASTNode));
    tempnode->nodetype=Continuestmt;
    tempnode->bro=NULL;
    tempnode->child=NULL;
    advance();
    if(look()==Lsemincolon)advance();
    return tempnode;
}

ASTNode *Parser(){
    return parsecompunit();
}