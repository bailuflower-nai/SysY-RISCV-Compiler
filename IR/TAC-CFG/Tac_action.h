#ifndef Tac_action
#define Tac_action

#include "Basic_datastructure.h"

void Inittac();
void largertac();
void Initlabel();
void largerlabel();
int new_label();
int tac_calculate_int(ASTNode *head);
float tac_calculate_float(ASTNode* head);
IRoperand labelopd(int labelidx);
IRoperand varopd(int symbolads);
IRoperand emptyopd();
IRoperand constint(int index);
IRoperand constfloat(float index);
IRoperand new_vreg();

void emit(IRop tempirop,IRoperand tempopd1,IRoperand tempopd2,IRoperand temprst);
void Initfunction_int(Symbol *tempsymbol,ASTNode *tempinit,int depth,int *index);//需要一个赋值时保持全局的位置索引
void Initfunction_float(Symbol *tempsymbol,ASTNode *tempinit,int depth,int *index);
int bytesize(Symbol tempsymbol);

bool issys(char *temp);
#endif