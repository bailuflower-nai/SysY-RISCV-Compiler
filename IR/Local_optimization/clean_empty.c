#include "Basic_datastructure.h"

extern Roughbb roughbb;
extern Symbolset symbolset;
extern Tacset tacset;
extern Label label;

void clean_empty(){
    for(int i=0;i<roughbb.funcnum;i++){
        CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
        int endflag=1;
        while(endflag){
            endflag=0;
            int *empty_block=(int*)calloc(cfg->blocknum,sizeof(int));
             int *goto_block=(int*)calloc(cfg->blocknum,sizeof(int));
            int emptynum=0;
             int gotonum=0;
            for(int j=1;j<cfg->blocknum;j++){//第一个不能删
                Bblock *curblock=&(cfg->bblock[j]);
                if(curblock->startcode==curblock->endcode && curblock->backnum==1)empty_block[emptynum++]=j;
                else if(curblock->endcode-curblock->startcode==1 && tacset.taccode[curblock->endcode].irop==IRgoto){
                    goto_block[gotonum++]=j;
                }
            }
            for(int j=0;j<emptynum;j++){
                int curblockid=empty_block[j];
                int curlabel=cfg->bblock[curblockid].blocklabel;//现在的空块label是谁，后面修改控制流要用
                int backlabel=cfg->bblock[cfg->bblock[curblockid].back[0]].blocklabel;//空块是自然落入
                for(int k=0;k<cfg->bblock[curblockid].frontnum;k++){
                    int frontblockid=cfg->bblock[curblockid].front[k];
                    Tac *frontend=&(tacset.taccode[cfg->bblock[frontblockid].endcode]);
                    if(frontend->irop==IRgoto){
                        if(frontend->opd1.data.labelads==curlabel){
                            frontend->opd1.data.labelads=backlabel;
                            endflag=1;
                        }
                    }
                    else if(frontend->irop==IRbr){
                        if(frontend->opd1.data.labelads==curlabel){
                            frontend->opd1.data.labelads=backlabel;
                            endflag=1;
                        }
                        if(frontend->opd2.data.labelads==curlabel){
                            frontend->opd2.data.labelads=backlabel;
                            endflag=1;
                        }
                    }

                    for(int m=0;m<cfg->bblock[frontblockid].backnum;m++){//前驱的后继问题
                        if(cfg->bblock[frontblockid].back[m]==curblockid){
                            int ifin_front=0;
                            for(int s=0;s<cfg->bblock[frontblockid].backnum;s++){
                                if(cfg->bblock[frontblockid].back[s]==cfg->bblock[curblockid].back[0]){
                                    ifin_front=1;
                                    break;
                                }
                            }
                            if(!ifin_front){
                                cfg->bblock[frontblockid].back[m]=cfg->bblock[curblockid].back[0];
                            }
                            else{
                                for(int s=m;s<cfg->bblock[frontblockid].backnum-1;s++){
                                    cfg->bblock[frontblockid].back[s]=cfg->bblock[frontblockid].back[s+1];
                                }
                                cfg->bblock[frontblockid].backnum--;
                            }
                            break;
                        }
                    }
                }

                Bblock *backblock=&(cfg->bblock[cfg->bblock[curblockid].back[0]]);
                int *new_front=(int*)calloc(cfg->blocknum,sizeof(int));
                int new_num=0;
                for(int k=0;k<backblock->frontnum;k++){
                    int temp=backblock->front[k];
                    if(temp!=curblockid){
                        int ifin_new=0;
                        for(int m=0;m<new_num;m++){
                            if(new_front[m]==temp){
                                ifin_new=1;
                                break;
                            }
                        }
                        if(!ifin_new)new_front[new_num++]=temp;
                    }
                }
                for(int k=0;k<cfg->bblock[curblockid].frontnum;k++){
                    int temp=cfg->bblock[curblockid].front[k];
                    int ifin_new=0;
                    for(int m=0;m<new_num;m++){
                        if(new_front[m]==temp){
                            ifin_new=1;
                            break;
                        }
                    }
                    if(!ifin_new)new_front[new_num++]=temp;
                }
                free(backblock->front);
                backblock->front=new_front;
                backblock->frontnum=new_num;
                cfg->bblock[curblockid].backnum=0;
                cfg->bblock[curblockid].frontnum=0;
            }


            for(int j=0;j<gotonum;j++){
                int curblockid=goto_block[j];
                int curlabel=cfg->bblock[curblockid].blocklabel;
                int backlabel=cfg->bblock[cfg->bblock[curblockid].back[0]].blocklabel;
                for(int k=0;k<cfg->bblock[curblockid].frontnum;k++){
                    int frontblockid=cfg->bblock[curblockid].front[k];
                    Tac *frontend=&(tacset.taccode[cfg->bblock[frontblockid].endcode]);
                    if(frontend->irop==IRgoto){
                        if(frontend->opd1.data.labelads==curlabel){
                            frontend->opd1.data.labelads=backlabel;
                            endflag=1;
                        }
                    }
                    else if(frontend->irop==IRbr){
                        if(frontend->opd1.data.labelads==curlabel){
                            frontend->opd1.data.labelads=backlabel;
                            endflag=1;
                        }
                        if(frontend->opd2.data.labelads==curlabel){
                            frontend->opd2.data.labelads=backlabel;
                            endflag=1;
                        }
                    }

                    for(int m=0;m<cfg->bblock[frontblockid].backnum;m++){//前驱的后继问题
                        if(cfg->bblock[frontblockid].back[m]==curblockid){
                            int ifin_front=0;
                            for(int s=0;s<cfg->bblock[frontblockid].backnum;s++){
                                if(cfg->bblock[frontblockid].back[s]==cfg->bblock[curblockid].back[0]){
                                    ifin_front=1;
                                    break;
                                }
                            }
                            if(!ifin_front){
                                cfg->bblock[frontblockid].back[m]=cfg->bblock[curblockid].back[0];
                            }
                            else{
                                for(int s=m;s<cfg->bblock[frontblockid].backnum-1;s++){
                                    cfg->bblock[frontblockid].back[s]=cfg->bblock[frontblockid].back[s+1];
                                }
                                cfg->bblock[frontblockid].backnum--;
                            }
                            break;
                        }
                    }
                }
                Bblock *backblock=&(cfg->bblock[cfg->bblock[curblockid].back[0]]);
                int *new_front=(int*)calloc(cfg->blocknum,sizeof(int));
                int new_num=0;
                for(int k=0;k<backblock->frontnum;k++){
                    int temp=backblock->front[k];
                    if(temp!=curblockid){
                        int ifin_new=0;
                        for(int m=0;m<new_num;m++){
                            if(new_front[m]==temp){
                                ifin_new=1;
                                break;
                            }
                        }
                        if(!ifin_new)new_front[new_num++]=temp;
                    }
                }
                for(int k=0;k<cfg->bblock[curblockid].frontnum;k++){
                    int temp=cfg->bblock[curblockid].front[k];
                    int ifin_new=0;
                    for(int m=0;m<new_num;m++){
                        if(new_front[m]==temp){
                            ifin_new=1;
                            break;
                        }
                    }
                    if(!ifin_new)new_front[new_num++]=temp;
                }
                free(backblock->front);
                backblock->front=new_front;
                backblock->frontnum=new_num;
                cfg->bblock[curblockid].backnum=0;
                cfg->bblock[curblockid].frontnum=0;
            }
            free(empty_block);
            free(goto_block);
        }
    }

}