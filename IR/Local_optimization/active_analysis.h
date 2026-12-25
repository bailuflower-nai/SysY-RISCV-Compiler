#ifndef active_analysis
#define active_analysis

#include "Basic_datastructure.h"

typedef struct Vector{
    unsigned int *vector;
    int vsize;
}Vector;

Vector* Initvector(int size);
int iflocalvar_notargarray(IRoperand opd);
void addinvector(Vector *temp,int reg);
void moveoutvector(Vector *temp,int reg);
void addinvector(Vector *temp,int reg);
void vunion(Vector *tempa,Vector *tempb,Vector *an);
void vintersect(Vector *tempa,Vector *tempb,Vector *an);
int ifkilled(Vector *temp,int reg);
void addue(IRoperand opd,Vector *curkill,Vector *curue);
void addkill(IRoperand opd,Vector *curkill);
void addcurlive(IRoperand opd,Vector *curlive,int vregsize);
void init0_live(Vector *templive);
int ifnotsame(Vector *tempa,Vector *tempb);
void copy(Vector *liveout,Vector *templive);
void dfs(int id,int *visited,CFG *cfg,int *order,int *index);


#endif