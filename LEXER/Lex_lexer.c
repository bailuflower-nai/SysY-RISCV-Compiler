#include "Lex_action.h"

extern Sourcefile sourcefile;
extern int sourcefilepos;
extern int sourcefileline;

static void error(const char *msg,int errorline){
    fprintf(stderr,"Line %d : %s\n",errorline,msg);
}
//注释处理
void consume_comment1(){
    move();
    move();
    while(sourcefilepos<sourcefile.length && peek()!='\n')move();
}
//注释带来的换行符交由skipwhite()处理
void consume_comment2(){
    move();
    move();
    while(sourcefilepos<sourcefile.length){
        if(peek()=='*' && peeknext()=='/'){
            move();
            move();
            break;
        }
        else move();
    }
}
/*同理，这里不处理换行符，因为换行符可能有多个*/
//接下来处理标识符和字符串字面量和数字，这部分有返回值，将会返回一个Token结构体
Token consume_Lident_or_Lkey(){
    Token cur_word;
    cur_word.line=sourcefileline;
    int volume=256;
    cur_word.lexeme=(char*)malloc(sizeof(char)*volume);
    int len=0;
    while(sourcefilepos<sourcefile.length && (isalnum(peek()) || peek()=='_')){
        if(len>=volume){
            volume*=2;
            cur_word.lexeme=realloc(cur_word.lexeme,sizeof(char)*volume);
        }
        cur_word.lexeme[len++]=move();
    }
    if(len>=volume){
        volume+=1;
        cur_word.lexeme=realloc(cur_word.lexeme,sizeof(char)*volume);
    }
    cur_word.lexeme[len]='\0';

    char *temp=cur_word.lexeme;
    if(!strcmp(temp,"int"))cur_word.chartype=Lint;
    else if(!strcmp(temp,"float"))cur_word.chartype=Lfloat;
    else if(!strcmp(temp,"const"))cur_word.chartype=Lconst;
    else if(!strcmp(temp,"void"))cur_word.chartype=Lvoid;
    else if(!strcmp(temp,"if"))cur_word.chartype=Lif;
    else if(!strcmp(temp,"else"))cur_word.chartype=Lelse;
    else if(!strcmp(temp,"while"))cur_word.chartype=Lwhile;
    else if(!strcmp(temp,"break"))cur_word.chartype=Lbreak;
    else if(!strcmp(temp,"continue"))cur_word.chartype=Lcontinue;
    else if(!strcmp(temp,"return"))cur_word.chartype=Lreturn;
    else cur_word.chartype=Lident;

    return cur_word;
}
Token consume_Loperator(){
    Token cur_word;
    cur_word.line=sourcefileline;
    int volume=20;
    cur_word.lexeme=(char*)malloc(sizeof(char)*volume);
    int len=0;
    //开始匹配
    switch (peek()){
        case '+':cur_word.lexeme[len++]=move();cur_word.chartype=Lplus;break;
        case '-':cur_word.lexeme[len++]=move();cur_word.chartype=Lminus;break;
        case '*':cur_word.lexeme[len++]=move();cur_word.chartype=Lmultiply;break;
        case '/':cur_word.lexeme[len++]=move();cur_word.chartype=Ldivide;break;
        case '%':cur_word.lexeme[len++]=move();cur_word.chartype=Lmodulo;break;
        case ';':cur_word.lexeme[len++]=move();cur_word.chartype=Lsemincolon;break;
        case ',':cur_word.lexeme[len++]=move();cur_word.chartype=Lcomma;break;
        case '(':cur_word.lexeme[len++]=move();cur_word.chartype=Llparent;break;
        case ')':cur_word.lexeme[len++]=move();cur_word.chartype=Lrparent;break;
        case '[':cur_word.lexeme[len++]=move();cur_word.chartype=Llbracket;break;
        case ']':cur_word.lexeme[len++]=move();cur_word.chartype=Lrbracket;break;
        case '{':cur_word.lexeme[len++]=move();cur_word.chartype=Llbrace;break;
        case '}':cur_word.lexeme[len++]=move();cur_word.chartype=Lrbrace;break;
        case '&':
        if(peeknext()=='&'){
            cur_word.lexeme[len++]=move();
            cur_word.lexeme[len++]=move();
            cur_word.chartype=Land;
            break;
        }
        else{
            error("invalid operator in SysY2022",cur_word.line);
            cur_word.chartype=Lerror;
            return cur_word;
        }
        case '|':
        if(peeknext()=='|'){
            cur_word.lexeme[len++]=move();
            cur_word.lexeme[len++]=move();
            cur_word.chartype=Lor;
            break;
        }
        else{
            error("invalid operator for SysY2022",cur_word.line);
            cur_word.chartype=Lerror;
            return cur_word;
        }
        case '=':cur_word.lexeme[len++]=move();
        if(peek()=='='){
            cur_word.lexeme[len++]=move();
            cur_word.chartype=Lequal;
        }
        else cur_word.chartype=Lassign;
        break;
        case '!':cur_word.lexeme[len++]=move();
        if(peek()=='='){
            cur_word.lexeme[len++]=move();
            cur_word.chartype=Lnequal;
        }
        else cur_word.chartype=Lnot;
        break;
        case '>':cur_word.lexeme[len++]=move();
        if(peek()=='='){
            cur_word.lexeme[len++]=move();
            cur_word.chartype=Lmequal;
        }
        else cur_word.chartype=Lmore;
        break;
        case '<':cur_word.lexeme[len++]=move();
        if(peek()=='='){
            cur_word.lexeme[len++]=move();
            cur_word.chartype=Llequal;
        }
        else cur_word.chartype=Lless;
        break;
        default:
        if(peek()=='\0'){
            cur_word.lexeme[0]='\0';
            cur_word.chartype=Leof;
            return cur_word;
        }
        error("illegal char for SysY2022",cur_word.line);
        cur_word.chartype=Lerror;
        return cur_word;
    }
    cur_word.lexeme[len]='\0';
    return cur_word;
}

Token consume_Lstrlit(){
    Token cur_word;
    cur_word.line=sourcefileline;
    int volume=256;
    cur_word.lexeme=(char*)malloc(sizeof(char)*volume);
    int len=0;
    
    move();
    while(sourcefilepos<sourcefile.length && peek()!='\n'){
        if(peek()=='\\'){
            if(len>=volume){
                volume*=2;
                cur_word.lexeme=realloc(cur_word.lexeme,sizeof(char)*volume);
            }
            cur_word.lexeme[len++]=move();
            if(sourcefilepos<sourcefile.length)cur_word.lexeme[len++]=move();
        }
        else if(peek()=='"'){
            if(len>=volume){
                volume*=2;
                cur_word.lexeme=realloc(cur_word.lexeme,sizeof(char)*volume);
            }
            move();
            cur_word.lexeme[len]='\0';
            cur_word.chartype=Lstrlit;
            return cur_word;
        }
        else cur_word.lexeme[len++]=move();
    }

    error("lack of \" in the end of string",cur_word.line);
    cur_word.chartype=Lerror;
    return cur_word;
}
Token consume_Lnum(){
    Token cur_word;
    cur_word.line=sourcefileline;
    int volume=256;
    cur_word.lexeme=(char*)malloc(sizeof(char)*volume);
    int len=0;
    
    int base=10;
    int isfloat=0;//辅助

    if(peek()=='.'){//就是以0.多少开头的数
        isfloat=1;
        base=10;
    }

    if(peek()=='0'){
        char next=peeknext();
        if(next=='x' || next=='X'){
            base=16;
            cur_word.lexeme[len++]=move();
            cur_word.lexeme[len++]=move();
        }
        else if(next=='.' || next=='e' || next=='E'){
            base=10;
        }
        else if(next>='0' && next<='9'){
            int index=sourcefilepos+1;
            while(index<sourcefile.length && isdigit(sourcefile.charfile[index]))index++;//判断他到底是8进制还是十进制小数
            char judge=(index<sourcefile.length)?sourcefile.charfile[index]:0;
            if(judge=='.' || judge=='e' || judge=='E')base=10;//十进制不吃前缀
            else{
                base=8;
                cur_word.lexeme[len++]=move();
            }//处理前缀
        }
        else{
            base=10;
        }
    }

    if(peek()!='.'){
        if(base==10){
            char first=peek();
            if(first>='0' && first<='9'){
                if(len>=volume){
                    volume*=2;
                    cur_word.lexeme=realloc(cur_word.lexeme,sizeof(char)*volume);
                }
                cur_word.lexeme[len++]=move();
                if(first=='0' && isdigit(peek())){
                    int index=sourcefilepos+1;
                    while(index<sourcefile.length && isdigit(sourcefile.charfile[index]))index++;//判断他是不是十进制小数
                    char judge=(index<sourcefile.length)?sourcefile.charfile[index]:0;
                    if(judge=='.' || judge=='e' || judge=='E');
                    else{
                        error("invalid leading zero in the number",cur_word.line);
                        cur_word.chartype=Lerror;
                        return cur_word;
                    }
                }
                while(isdigit(peek())){
                    if(len>=volume){
                        volume*=2;
                        cur_word.lexeme=realloc(cur_word.lexeme,sizeof(char)*volume);
                    }
                    cur_word.lexeme[len++]=move();
                }
            }
            else{
                error("invalid char in number",cur_word.line);
                cur_word.chartype=Lerror;
                return cur_word;
            }
        }
        else if(base==16){
            while(isxdigit(peek())){
                if(len>=volume){
                    volume*=2;
                    cur_word.lexeme=realloc(cur_word.lexeme,sizeof(char)*volume);
                }
                cur_word.lexeme[len++]=move();
            }
        }

        else if(base==8){
            while(peek()>='0' && peek()<='7'){
                if(len>=volume){
                    volume*=2;
                    cur_word.lexeme=realloc(cur_word.lexeme,sizeof(char)*volume);
                }
                cur_word.lexeme[len++]=move();
            }
            if(isdigit(peek())){
                error("wrong octal number",cur_word.line);
                cur_word.chartype=Lerror;
                return cur_word;
            }
        }
    }

    //处理浮点数部分
    if(peek()=='.' || peek()=='e' || peek()=='E' || (base==16 && (peek()=='p' || peek()=='P'))){
        if(base==8){
            error("octal number cannot have exponent part",cur_word.line);
            cur_word.chartype=Lerror;
            return cur_word;
        }
        isfloat=1;

        if(peek()=='.'){
            if(len>=volume){
                volume*=2;
                cur_word.lexeme=realloc(cur_word.lexeme,sizeof(char)*volume);
            }
            cur_word.lexeme[len++]=move();
            while((base==16)?isxdigit(peek()):isdigit(peek())){
                if(len>=volume){
                    volume*=2;
                    cur_word.lexeme=realloc(cur_word.lexeme,sizeof(char)*volume);
                }
                cur_word.lexeme[len++]=move();
            }
        }

        if(peek()=='e' || peek()=='E' || (base==16 && (peek()=='p' || peek()=='P'))){
            if(len>=volume){
                volume*=2;
                cur_word.lexeme=realloc(cur_word.lexeme,sizeof(char)*volume);
            }
            cur_word.lexeme[len++]=move();
            if(peek()=='+' || peek()=='-')cur_word.lexeme[len++]=move();
            while(isdigit(peek())){
                if(len>=volume){
                    volume*=2;
                    cur_word.lexeme=realloc(cur_word.lexeme,sizeof(char)*volume);
                }
                cur_word.lexeme[len++]=move();
            }
        }

        if(peek()=='f' || peek()=='F' || peek()=='l' || peek()=='L'){
            if(len>=volume){
                volume*=2;
                cur_word.lexeme=realloc(cur_word.lexeme,sizeof(char)*volume);
            }
            cur_word.lexeme[len++]=move();
        }
    }
    cur_word.lexeme[len]='\0';
    
    if(isalnum(peek()) || peek()=='_'){
        error("invalid char in number or wrong ident",cur_word.line);
        cur_word.chartype=Lerror;
        while(isalnum(peek()) || peek()=='_')move();
        return cur_word;
    }
    //至此，数字转字符串处理完毕
    //格式化
    if(isfloat){
        char *endptr;
        double val=strtod(cur_word.lexeme,&endptr);
        if(*endptr!='\0'){
            error("invalid char in the number",cur_word.line);
            cur_word.chartype=Lerror;
            return cur_word;
        }

        snprintf(cur_word.lexeme,volume*sizeof(char),"%.17g",val);
        cur_word.chartype=Lfloatlit;
    }
    else{
        unsigned long long val;
        if(base==10){
            char *endptr;
            val=strtoull(cur_word.lexeme,&endptr,10);
            if(*endptr!='\0'){
                error("invalid char in int number",cur_word.line);
                cur_word.chartype=Lerror;
                return cur_word;
            }
        }
        else if(base==16){
            char *endptr;
            val=strtoull(cur_word.lexeme,&endptr,16);
            if(*endptr!='\0'){
                error("invalid char in int number",cur_word.line);
                cur_word.chartype=Lerror;
                return cur_word;
            }
        }
        else{
            char *endptr;
            val=strtoull(cur_word.lexeme,&endptr,8);
            if(*endptr!='\0'){
                error("invalid char in int number",cur_word.line);
                cur_word.chartype=Lerror;
                return cur_word;
            }
        }
        snprintf(cur_word.lexeme,volume*sizeof(char),"%llu",val);
        cur_word.chartype=Lintlit;
    }

    return cur_word;
}

Token* Lexer(int *tokencount){
    int maxsize=1000;
    int tokensize=0;
    Token *tokenfile=(Token*)malloc(sizeof(Token)*maxsize);
    while(sourcefilepos<sourcefile.length){

        if(tokensize>=maxsize){
            maxsize+=1000;
            tokenfile=(Token*)realloc(tokenfile,sizeof(Token)*maxsize);
        }

        skipwhite();//空白符
        char cur=peek();
        if(cur=='/'){
            if(peeknext()=='/'){
                consume_comment1();
                continue;
            }
            else if(peeknext()=='*'){
                consume_comment2();
                continue;
            }
        }//注释

        //开始识别
        if(isalpha(cur) || cur=='_'){
            tokenfile[tokensize++]=consume_Lident_or_Lkey();
        }
        else if(isdigit(cur) || cur=='.'){
            tokenfile[tokensize++]=consume_Lnum();
        }
        else if(cur=='"'){
            tokenfile[tokensize++]=consume_Lstrlit();
        }
        else{
            tokenfile[tokensize++]=consume_Loperator();
        }
        if(tokenfile[tokensize-1].chartype==Leof)break;
    }
    *tokencount=tokensize;
    return tokenfile;
}