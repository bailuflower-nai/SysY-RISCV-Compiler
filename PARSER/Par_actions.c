#include "Basic_datastructure.h"

extern int tokenfilepos;
extern int tokencount;
extern Token *tokenfile;

TokenType look(){
    if(tokenfilepos<tokencount)return tokenfile[tokenfilepos].chartype;
    return Leof;
}

TokenType lookahead(){
    if(tokenfilepos+1<tokencount)return tokenfile[tokenfilepos+1].chartype;
    return Leof;
}

TokenType lookahead2(){
    if(tokenfilepos+2<tokencount)return tokenfile[tokenfilepos+2].chartype;
    return Leof;
}

Token advance(){
    if(tokenfilepos<tokencount){
        return tokenfile[tokenfilepos++];
    }
    else{
        Token temp;
        temp.chartype=Leof;
        return temp;//理论上这个分支不会到达
    }
}

char *matchfunc(){
    TokenType c=tokenfile[tokenfilepos].chartype;
    switch(c){
        case Lfloat:return "float";
        case Lint:return "int";
        case Lvoid:return "void";
        default:return "error";
    }
}

char *matchdecl(){
    TokenType c=tokenfile[tokenfilepos].chartype;
    switch(c){
        case Lfloat:return "float";
        case Lint:return "int";
        case Lconst:return "const";
        default:return "error";
    }
}

char *matchopadd(){
    TokenType c=tokenfile[tokenfilepos].chartype;
    switch(c){
        case Lplus:return "+";
        case Lminus:return "-";
        default:return "error";
    }
}

char *matchopmult(){
    TokenType c=tokenfile[tokenfilepos].chartype;
    switch(c){
        case Lmultiply:return "*";
        case Ldivide:return "/";
        case Lmodulo:return "%";
        default:return "error";
    }
}
char *matchoprel(){
    TokenType c=tokenfile[tokenfilepos].chartype;
    switch(c){
        case Llequal:return "<=";
        case Lmequal:return ">=";
        case Lless:return "<";
        case Lmore:return ">";
        default:return "error";
    }
}

char *matchopeq(){
    TokenType c=tokenfile[tokenfilepos].chartype;
    switch(c){
        case Lequal:return "==";
        case Lnequal:return "!=";
        default:return "error";
    }
}

void skip_until(TokenType tokentype){
    while(tokenfilepos<tokencount && look()!=tokentype && look()!=Leof)advance();
}//错误修复手段