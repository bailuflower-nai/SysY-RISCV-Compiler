#include "Basic_datastructure.h"

extern Sourcefile sourcefile;
extern int sourcefilepos;
extern int sourcefileline;

char peek(){
    if(sourcefilepos<sourcefile.length)
         return sourcefile.charfile[sourcefilepos];
    else return '\0';
}//查看当前字符但不移动，用于判断   可接受'\0'

char peeknext(){
    if(sourcefilepos+1<sourcefile.length)
         return sourcefile.charfile[sourcefilepos+1];
    else return '\0';
}//同理

char move(){
    char c=peek();
    if(c=='\0')return '\0';
    if(c=='\n')sourcefileline++;
    
    sourcefilepos++;
    return c;
}//移动，可返回当前字符

void skipwhite(){
    while(1){
        char c=peek();
        if(c=='\0')break;
        if(isspace(c))move();
        else break;
    }
}
