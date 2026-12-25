#ifndef Sem_action
#define Sem_action

#include "Basic_datastructure.h"

void Initstack(Symbolstack *symbolstack);
void largerstack(Symbolstack *symbolstack);
int search(Symbolstack *symbolstack,char *var);
void push(Symbolstack *symbolstack,int ads);
void pop(Symbolstack *symbolstack,int startpos);
void Initsymbolset();
void largersymbolset();
int hashads(char *temp);
int calculate_int(ASTNode *head,Symbolstack *symbolstack);
float calculate_float(ASTNode *head,Symbolstack *symbolstack);
void systemins(Symbolstack *symbolstack);

#endif