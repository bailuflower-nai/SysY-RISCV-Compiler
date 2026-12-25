#include "Cfg_action.h"

Roughbb roughbb;
extern Tacset tacset;
char *tempjudge=NULL;

extern bool op_flag;

extern void reach_analysis();
extern void active_analysis();
extern void const_folding();
extern void clean_empty();
extern void goto_adding();
extern void reg_renaming();
extern void SSA();
extern void SCCP();
extern void LICM();
extern void DCE();
extern void GVN();
extern void Reg_allocation();
//extern void SRA();
extern void OUT_SSA();
extern void LOOP_tran(int *ifchange);
extern void Function_elim(int *ifchange);
extern void mov_cleaning();

IRoperand **all_typeset;

void freebb(){
    free(roughbb.funcsymbolset);
    free(roughbb.bbend);
}

void Generate_cfg(){

    if(!op_flag){
        int endflag=1;
        int added=0;
        while(endflag){
            endflag=0;
            int oldcodenum=tacset.codenum;
            Initbb();
            Generate_roughbb();
            for(int i=0;i<roughbb.funcnum;i++){
                Generate_funcbb(i);       
            }
            if(!added){
                goto_adding();
                added=1;
            }
            clean_empty();
            reach_analysis();
            active_analysis();//数据流式dce
            if(tacset.codenum!=oldcodenum){
                endflag=1;
                freebb();
            }
        }
        all_typeset=(IRoperand**)malloc(sizeof(IRoperand*)*roughbb.funcnum);
        for(int i=0;i<roughbb.funcnum;i++){
            CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
            int vregsize=roughbb.funcsymbolset[i]->infor.func.vregnum;
            int localidx=roughbb.funcsymbolset[i]->infor.func.localnum;
            IRoperand *curtypeset=(IRoperand*)malloc(sizeof(IRoperand)*(vregsize+localidx));
            bool *ifsign=(bool*)calloc(vregsize+localidx,sizeof(bool));
            for(int i=0;i<cfg->blocknum;i++){
                Bblock *curblock=&(cfg->bblock[i]);
                for(int j=curblock->startcode;j<=curblock->endcode;j++){
                    Tac *curtac=&(tacset.taccode[j]);
                    if(curtac->rst.optype==OPreg){
                        if(ifsign[curtac->rst.regid])continue;
                        curtypeset[curtac->rst.regid]=curtac->rst;
                        ifsign[curtac->rst.regid]=true;
                    }
                    if(curtac->opd1.optype==OPreg){
                        if(ifsign[curtac->opd1.regid])continue;
                        curtypeset[curtac->opd1.regid]=curtac->opd1;
                        ifsign[curtac->opd1.regid]=true;
                    }
                    if(curtac->opd2.optype==OPreg){
                        if(ifsign[curtac->opd2.regid])continue;
                        curtypeset[curtac->opd2.regid]=curtac->rst;
                        ifsign[curtac->opd2.regid]=true;
                    }
                }
            }
            free(ifsign);
            all_typeset[i]=curtypeset;
        }

        SSA();
        OUT_SSA();

        endflag=1;
        while(endflag){
            endflag=0;
            int oldcodenum=tacset.codenum;
            freebb();//此时block的相对位置都没有改变，可以继续优化
            Initbb();
            Generate_roughbb();
            for(int i=0;i<roughbb.funcnum;i++){
                Generate_funcbb(i);       
            }
            clean_empty();
            reach_analysis();
            active_analysis();
            if(tacset.codenum!=oldcodenum)endflag=1;
        }

        for(int i=0;i<roughbb.funcnum;i++)free(all_typeset[i]);

        reg_renaming();
        Reg_allocation();
    }
    else{
        int endflag=1;
        int added=0;
        while(endflag){
            endflag=0;
            int oldcodenum=tacset.codenum;
            Initbb();
            Generate_roughbb();
            for(int i=0;i<roughbb.funcnum;i++){
                Generate_funcbb(i);       
            }
            const_folding();
            for(int i=0;i<roughbb.funcnum;i++){
                Generate_funcbb(i);       
            }
            if(!added){
                goto_adding();
                added=1;
            }
            clean_empty();
            reach_analysis();
            active_analysis();//数据流式dce
            if(tacset.codenum!=oldcodenum){
                endflag=1;
                freebb();
            }
        }
        all_typeset=(IRoperand**)malloc(sizeof(IRoperand*)*roughbb.funcnum);
        for(int i=0;i<roughbb.funcnum;i++){
            CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
            int vregsize=roughbb.funcsymbolset[i]->infor.func.vregnum;
            int localidx=roughbb.funcsymbolset[i]->infor.func.localnum;
            IRoperand *curtypeset=(IRoperand*)malloc(sizeof(IRoperand)*(vregsize+localidx));
            bool *ifsign=(bool*)calloc(vregsize+localidx,sizeof(bool));
            for(int i=0;i<cfg->blocknum;i++){
                Bblock *curblock=&(cfg->bblock[i]);
                for(int j=curblock->startcode;j<=curblock->endcode;j++){
                    Tac *curtac=&(tacset.taccode[j]);
                    if(curtac->rst.optype==OPreg){
                        if(ifsign[curtac->rst.regid])continue;
                        curtypeset[curtac->rst.regid]=curtac->rst;
                        ifsign[curtac->rst.regid]=true;
                    }
                    if(curtac->opd1.optype==OPreg){
                        if(ifsign[curtac->opd1.regid])continue;
                        curtypeset[curtac->opd1.regid]=curtac->opd1;
                        ifsign[curtac->opd1.regid]=true;
                    }
                    if(curtac->opd2.optype==OPreg){
                        if(ifsign[curtac->opd2.regid])continue;
                        curtypeset[curtac->opd2.regid]=curtac->rst;
                        ifsign[curtac->opd2.regid]=true;
                    }
                }
            }
            free(ifsign);
            all_typeset[i]=curtypeset;
        }
        
        SSA();
        int indextemp=0;
        endflag=1;
        while(endflag){
            endflag=0;
            int oldcodenum=tacset.codenum;
            SCCP();
            DCE();//use式dce
            LICM();//这一步不产生死代码
            GVN();
            DCE();
            if(tacset.codenum!=oldcodenum)endflag=1;
        }
        OUT_SSA();

        endflag=1;
        while(endflag){
            endflag=0;
            int oldcodenum=tacset.codenum;
            freebb();//此时block的相对位置都没有改变，可以继续优化
            Initbb();
            Generate_roughbb();
            for(int i=0;i<roughbb.funcnum;i++){
                Generate_funcbb(i);       
            }
            clean_empty();
            reach_analysis();
            active_analysis();
            if(tacset.codenum!=oldcodenum)endflag=1;
        }

        for(int i=0;i<roughbb.funcnum;i++){//锚定寄存器性质在最初的tac阶段，避免漂移产生
            // for(int regid=0;regid<roughbb.funcsymbolset[i]->infor.func.localnum+roughbb.funcsymbolset[i]->infor.func.vregnum;regid++){
            //     printf("regid%d,%s\n",regid,all_typeset[i][regid]==0?"int":"float");
            // }
            CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
            for(int j=0;j<cfg->blocknum;j++){
                Bblock *curblock=&(cfg->bblock[j]);
                for(int k=curblock->startcode;k<=curblock->endcode;k++){
                    Tac *curtac=&(tacset.taccode[k]);
                    if(curtac->opd1.optype==OPreg){
                        curtac->opd1.regtype=all_typeset[i][curtac->opd1.regid].regtype;
                        curtac->opd1.adstype=all_typeset[i][curtac->opd1.regid].adstype;
                    }
                    if(curtac->rst.optype==OPreg){
                        curtac->rst.regtype=all_typeset[i][curtac->rst.regid].regtype;
                        curtac->rst.adstype=all_typeset[i][curtac->rst.regid].adstype;
                    }
                    if(curtac->opd2.optype==OPreg){
                        curtac->opd2.regtype=all_typeset[i][curtac->opd2.regid].regtype;
                        curtac->opd2.adstype=all_typeset[i][curtac->opd2.regid].adstype;
                    }
                }
            }
            free(all_typeset[i]);
        }



        reg_renaming();

        int ifchange=0;
        LOOP_tran(&ifchange);
        if(ifchange){
            freebb();//此时block的相对位置都没有改变，可以继续优化
            Initbb();
            Generate_roughbb();
            for(int i=0;i<roughbb.funcnum;i++){
                Generate_funcbb(i);       
            }
        }

        ifchange=0;
        Function_elim(&ifchange);
        if(ifchange){
            freebb();//此时block的相对位置都没有改变，可以继续优化
            Initbb();
            Generate_roughbb();
            for(int i=0;i<roughbb.funcnum;i++){
                Generate_funcbb(i);       
            }
            mov_cleaning();
            active_analysis();
        }

        Reg_allocation();
    }

    free(all_typeset);
}