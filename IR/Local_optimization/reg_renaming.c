#include "Basic_datastructure.h"

extern Roughbb roughbb;
extern Tacset tacset;

void reg_renaming(){
    for(int i=0;i<roughbb.funcnum;i++){
        CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
        int vregsize=roughbb.funcsymbolset[i]->infor.func.vregnum;
        int localidx=roughbb.funcsymbolset[i]->infor.func.localnum;
        int new_regnum=0;
        int *new_reg=(int*)calloc(vregsize+localidx,sizeof(int));
        memset(new_reg,-1,sizeof(int)*(vregsize+localidx));
        for(int j=0;j<cfg->blocknum;j++){
            Bblock *curblock=&(cfg->bblock[j]);
            for(int k=curblock->startcode;k<=curblock->endcode;k++){
                Tac *curtac=&(tacset.taccode[k]);
                if(curtac->opd1.optype==OPreg){
                    int regid1=curtac->opd1.regid;
                    if(new_reg[regid1]!=-1){//已被赋值
                        curtac->opd1.regid=new_reg[regid1];
                    }
                    else{
                        new_reg[regid1]=new_regnum++;
                        curtac->opd1.regid=new_reg[regid1];
                    }
                }
                if(curtac->opd2.optype==OPreg){
                    int regid2=curtac->opd2.regid;
                    if(new_reg[regid2]!=-1){//已被赋值
                        curtac->opd2.regid=new_reg[regid2];
                    }
                    else{
                        new_reg[regid2]=new_regnum++;
                        curtac->opd2.regid=new_reg[regid2];
                    }
                }
                if(curtac->rst.optype==OPreg){
                    int regrst=curtac->rst.regid;
                    if(new_reg[regrst]!=-1){//已被赋值
                        curtac->rst.regid=new_reg[regrst];
                    }
                    else{
                        new_reg[regrst]=new_regnum++;
                        curtac->rst.regid=new_reg[regrst];
                    }
                }
            }
        }
        roughbb.funcsymbolset[i]->infor.func.vregnum=new_regnum;
        free(new_reg);
    }
}