#include "Basic_datastructure.h"

extern Roughbb roughbb;
extern Tacset tacset;
extern Label label;

Tac *gototac;
int gototacnum=0;

void goto_adding(){
    int all_block=0;
    for(int i=0;i<roughbb.funcnum;i++){
        CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
        all_block+=cfg->blocknum;
    }
    gototac=(Tac*)malloc(sizeof(Tac)*(tacset.codenum+all_block));
    for(int i=0;i<roughbb.funcnum;i++){
        CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
        int *new_startcode=(int*)calloc(cfg->blocknum,sizeof(int));
        int *new_endcode=(int*)calloc(cfg->blocknum,sizeof(int));
        for(int j=0;j<cfg->blocknum;j++){
            Bblock *curblock=&(cfg->bblock[j]);
            new_startcode[j]=gototacnum;
            for(int k=curblock->startcode;k<curblock->endcode;k++){
                Tac curtac=tacset.taccode[k];
                if(curtac.irop!=IRreturn && curtac.irop!=IRgoto && curtac.irop!=IRbr)gototac[gototacnum++]=curtac;
            }
            Tac endtac=tacset.taccode[curblock->endcode];
            if(endtac.irop==IRreturn)gototac[gototacnum++]=endtac;
            else if(endtac.irop==IRgoto || endtac.irop==IRbr)gototac[gototacnum++]=endtac;
            else if(curblock->backnum==1){
                gototac[gototacnum++]=endtac;
                gototac[gototacnum].irop=IRgoto;
                gototac[gototacnum].opd1.optype=OPlabel;
                gototac[gototacnum].opd1.data.labelads=cfg->bblock[curblock->back[0]].blocklabel;
                gototac[gototacnum].opd2.optype=OPnull;
                gototac[gototacnum].rst.optype=OPnull;
                gototacnum++;
            }
            new_endcode[j]=gototacnum-1;
        }
        for(int j=0;j<cfg->blocknum;j++){
            cfg->bblock[j].startcode=new_startcode[j];
            cfg->bblock[j].endcode=new_endcode[j];
            label.labelset[cfg->bblock[j].blocklabel]=new_startcode[j];
        }
        free(new_endcode);
        free(new_startcode);
    }
    free(tacset.taccode);
    tacset.taccode=gototac;
    tacset.codenum=gototacnum;

    for(int i=0;i<tacset.codenum;i++){
        if(tacset.taccode[i].irop==IRlabel){
            int cur=tacset.taccode[i].opd1.data.labelads;
            label.labelset[cur]=i;
        }
    }
}