#include "IR/Local_optimization/active_analysis.h"

extern Tacset tacset;
extern Roughbb roughbb;
extern Symbolset symbolset;
extern Label label;

// static void reg_ue_kill(Bblock curblock,Vector *curue,Vector *curkill,int vregsize){
//     int start=curblock.startcode;
//     int end=curblock.endcode;
//     for(int i=start;i<=end;i++){
//         Tac code=tacset.taccode[i];
//         switch(code.irop){
//             case IRadd:case IRmul:case IRsub:case IRdiv:case IRmod:case IRequal:case IRnequal:
//             case IRless:case IRmore:case IRlequal:case IRmequal://这类计算不会用到局部变量
//             addue(code.opd1,curkill,curue);
//             addue(code.opd2,curkill,curue);
//             addkill(code.rst,curkill);
//             break;
//             case IRmemset:
//             addue(code.opd1,curkill,curue);
//             addue(code.opd2,curkill,curue);
//             break;
//             case IRload:
//             if(code.opd1.optype==OPreg)addue(code.opd1,curkill,curue);
//             addkill(code.rst,curkill);
//             break;
//             case IRstore:
//             addue(code.rst,curkill,curue);
//             if(code.opd1.optype==OPreg)addue(code.opd1,curkill,curue);
//             break;
//             case IRads:
//             if(code.opd1.optype==OPreg)addue(code.opd1,curkill,curue);
//             addue(code.opd2,curkill,curue);
//             addkill(code.rst,curkill);
//             break;//opd2是偏移量
//             case IRparam:addkill(code.rst,curkill);break;
//             case IRmov:addue(code.opd1,curkill,curue);addkill(code.rst,curkill);break;
//             case IRgoto:case IRlabel:break;
//             case IRbr:addue(code.rst,curkill,curue);break;
//             case IRcall:addkill(code.rst,curkill);break;
//             case IRarg:addue(code.opd1,curkill,curue);break;
//             case IRreturn:addue(code.opd1,curkill,curue);break;
//             default:break;
//         }
//     }
// }

// static int reg_iflive(int regid,Vector *temp,int vregsize){
//     int reg=regid;
//     int index=reg>>5;
//     return temp->vector[index]>>(reg&31)&1u;
// }

// static void reg_dfs(int id,int *visited,CFG *cfg,int *order,int *index){
//     visited[id]=1;
//     for(int i=0;i<cfg->bblock[id].backnum;i++){
//         int backblockid=cfg->bblock[id].back[i];
//         if(!visited[backblockid]){
//             reg_dfs(backblockid,visited,cfg,order,index);
//         }
//     }
//     order[(*index)++]=id;
// }

// static void reg_liveness_analysis(CFG *cfg,int vregsize,Vector **liveout,Vector ** livein){
//     Vector **UEvar=(Vector**)malloc(sizeof(Vector*)*(cfg->blocknum));
//     Vector **Varkill=(Vector**)malloc(sizeof(Vector*)*(cfg->blocknum));
//     for(int i=0;i<cfg->blocknum;i++){
//         liveout[i]=Initvector(vregsize);
//         livein[i]=Initvector(vregsize);
//         UEvar[i]=Initvector(vregsize);
//         Varkill[i]=Initvector(vregsize);
//     }//initializing set
//     for(int i=0;i<cfg->blocknum;i++){
//         Bblock curblock=cfg->bblock[i];
//         reg_ue_kill(curblock,UEvar[i],Varkill[i],vregsize);//提前算好,因为是固定的
//     }
//     int *order=(int*)calloc(cfg->blocknum,sizeof(int));
//     int *visited=(int*)calloc(cfg->blocknum,sizeof(int));
//     int index=0;
//     reg_dfs(0,visited,cfg,order,&index);
//     free(visited);
//     int endflag=1;
//     Vector *tempinter=Initvector(vregsize);
//     Vector *templive=Initvector(vregsize);
//     while(endflag){
//         endflag=0;
//         for(int i=0;i<index;i++){
//             init0_live(templive);
//             for(int j=0;j<cfg->bblock[order[i]].backnum;j++){
//                 int backid=cfg->bblock[order[i]].back[j];
//                 vintersect(liveout[backid],Varkill[backid],tempinter);
//                 vunion(UEvar[backid],tempinter,tempinter);
//                 vunion(templive,tempinter,templive);
//             }
//             if(ifnotsame(templive,liveout[order[i]])){
//                 endflag=1;
//                 copy(templive,liveout[order[i]]);
//             }
//         }        
//     }//现在liveout和livein稳定了
//     for(int i=0;i<cfg->blocknum;i++){
//         vintersect(liveout[i],Varkill[i],tempinter);
//         vunion(UEvar[i],tempinter,livein[i]);
//     }
//     free(order);
//     free(tempinter->vector);
//     free(tempinter);
//     free(templive->vector);
//     free(templive);
//     for(int i=0;i<cfg->blocknum;i++){
//         free(UEvar[i]->vector);
//         free(UEvar[i]);
//         free(Varkill[i]->vector);
//         free(Varkill[i]);
//     }
//     free(UEvar);
//     free(Varkill);
// }

// Tac *mov_tacset;
// int mov_codenum=0;

// static void update_tacset(Tac *tempset,int curcodenum){
//     for(int i=curcodenum-1;i>=0;i--){
//         mov_codenum++;
//         mov_tacset[mov_codenum-1]=tempset[i];
//     }
// }

// static void mov_ddc(CFG *cfg,Vector **liveout,int vregsize){
//     for(int i=0;i<cfg->blocknum;i++){
//         Tac *tempset=(Tac*)malloc(sizeof(Tac)*(cfg->bblock[i].endcode-cfg->bblock[i].startcode+1));
//         int curcodenum=0;
//         Bblock curblock=cfg->bblock[i];
//         Vector *curlive=Initvector(vregsize);
//         copy(liveout[i],curlive);
//         for(int j=curblock.endcode;j>=curblock.startcode;j--){
//             Tac curcode=tacset.taccode[j];
//             switch(curcode.irop){
//                 case IRmemset:{
//                     curcodenum++;
//                     tempset[curcodenum-1]=curcode;
//                     break;
//                 }
//                 case IRload:
//                 if(curcode.rst.optype==OPreg){
//                     if(reg_iflive(curcode.rst.regid,curlive,vregsize)){
//                         moveoutlive(curcode.rst,curlive,vregsize);
//                         if(curcode.opd1.optype==OPreg)addcurlive(curcode.opd1,curlive,vregsize);
//                         curcodenum++;
//                         tempset[curcodenum-1]=curcode;
//                     }
//                     else;
//                 }
//                 else{
//                     curcodenum++;
//                     tempset[curcodenum-1]=curcode;
//                 }
//                 break;
//                 case IRstore:
//                 if(curcode.opd1.optype==OPvar){
//                     curcodenum++;
//                     tempset[curcodenum-1]=curcode;
//                 }
//                 else if(curcode.opd1.optype==OPreg){
//                     int arrayidx=iflocalarray(j,curcode,curblock,vregsize);
//                     if(arrayidx>-1){
//                         IRoperand virtual;
//                         virtual.optype=OPreg;
//                         virtual.regid=arrayidx;
//                         if(iflive(virtual,curlive,vregsize)){
// //                            moveoutlive(virtual,curlive,vregsize);
//                             addcurlive(curcode.opd1,curlive,vregsize);
//                             addcurlive(curcode.rst,curlive,vregsize);
//                             curcodenum++;
//                             tempset[curcodenum-1]=curcode;
//                         }
//                     }
//                     else{
//                         addcurlive(curcode.opd1,curlive,vregsize);
//                         addcurlive(curcode.rst,curlive,vregsize);
//                         curcodenum++;
//                         tempset[curcodenum-1]=curcode;
//                     }
//                 }
//                 else{
//                     addcurlive(curcode.rst,curlive,vregsize);
//                     curcodenum++;
//                     tempset[curcodenum-1]=curcode;
//                 }
//                 break;
//                 case IRads:
//                 if(curcode.rst.optype==OPreg){
//                     if(iflive(curcode.rst,curlive,vregsize)){
//                         moveoutlive(curcode.rst,curlive,vregsize);
//                         if(curcode.opd1.optype==OPreg)addcurlive(curcode.opd1,curlive,vregsize);
//                         else if(curcode.opd1.optype==OPvar && iflocalvar_notargarray(curcode.opd1))addcurlive(curcode.opd1,curlive,vregsize);
//                         if(curcode.opd2.optype==OPreg)addcurlive(curcode.opd2,curlive,vregsize);
//                         curcodenum++;
//                         tempset[curcodenum-1]=curcode;
//                     }
//                     else;
//                 }
//                 break;
//                 case IRparam:
//                 moveoutlive(curcode.rst,curlive,vregsize);
//                 curcodenum++;
//                 tempset[curcodenum-1]=curcode;
//                 break;
//                 case IRgoto:
//                 curcodenum++;
//                 tempset[curcodenum-1]=curcode;
//                 break;
//                 case IRbr:
//                 addcurlive(curcode.rst,curlive,vregsize);
//                 curcodenum++;
//                 tempset[curcodenum-1]=curcode;
//                 break;
//                 case IRlabel:
//                 curcodenum++;
//                 tempset[curcodenum-1]=curcode;
//                 break;
//                 case IRcall:
//                 moveoutlive(curcode.rst,curlive,vregsize);
//                 curcodenum++;
//                 tempset[curcodenum-1]=curcode;
//                 break;
//                 case IRarg:
//                 // if(curcode.opd1.optype==OPvar){
//                 //     printf("name:               %s\n",symbolset.sets[curcode.opd1.data.symbolads].symname);
//                 //     printf("              %d\n",symbolset.sets[curcode.opd1.data.symbolads].infor.var.localid);
//                 //     if(symbolset.sets[curcode.opd1.data.symbolads].infor.var.localid==0)printf("%s\n",symbolset.sets[curcode.opd1.data.symbolads].symname);
//                 // }
//                 addcurlive(curcode.opd1,curlive,vregsize);
//                 //printf("live????%d\n",iflive(curcode.opd1,curlive,vregsize));
//                 curcodenum++;
//                 tempset[curcodenum-1]=curcode;
//                 break;
//                 case IRreturn:
//                 addcurlive(curcode.opd1,curlive,vregsize);
//                 curcodenum++;
//                 tempset[curcodenum-1]=curcode;
//                 break;
//                 case IRsub:case IRadd:case IRmul:case IRdiv:case IRmod:case IRequal:case IRnequal:case IRless:
//                 case IRmore:case IRlequal:case IRmequal:
//                 if(curcode.rst.optype==OPreg){
//                     if(iflive(curcode.rst,curlive,vregsize)){//如果真的在curlive，也就是说被重定义了
//                         moveoutlive(curcode.rst,curlive,vregsize);
//                         addcurlive(curcode.opd1,curlive,vregsize);
//                         addcurlive(curcode.opd2,curlive,vregsize);
//                         curcodenum++;
//                         tempset[curcodenum-1]=curcode;
//                     }
//                     else;//被删除
//                 }
//                 else{
//                     curcodenum++;
//                     tempset[curcodenum-1]=curcode;
//                 }
//                 break;
//                 case IRmov:
//                 if(curcode.rst.optype==OPreg){
//                     if(iflive(curcode.rst,curlive,vregsize)){
//                         moveoutlive(curcode.rst,curlive,vregsize);
//                         addcurlive(curcode.opd1,curlive,vregsize);
//                         curcodenum++;
//                         tempset[curcodenum-1]=curcode;
//                         break;
//                     }
//                     else break;
//                 }
//                 else{
//                     curcodenum++;
//                     tempset[curcodenum-1]=curcode;
//                     break;
//                 }
//                 default:break;
//             }
//         }
//         free(curlive->vector);
//         free(curlive);
//         cfg->bblock[i].startcode=mov_codenum;
//         update_tacset(tempset,curcodenum);
//         free(tempset);
//         cfg->bblock[i].endcode=mov_codenum-1;
//     }
// }

void love_kaltsit(Tac *curtac,Bblock *curblock,int begin){//为防止出现像循环变量误替换的情况，mov仅发生到这个block内的下一次定义被替换寄存器
    IRoperand target=curtac->rst;
    IRoperand new=curtac->opd1;
    for(int i=begin;i<=curblock->endcode;i++){
        Tac *temp=&(tacset.taccode[i]);
        switch(temp->irop){
            case IRadd:case IRsub:case IRmul:case IRdiv:case IRmod:case IRequal:case IRnequal:case IRless:case IRmore:
            case IRlequal:case IRmequal:case IRads:{
                if(temp->rst.optype==OPreg && temp->rst.regid==target.regid)return;
                if(temp->opd1.optype==OPreg && temp->opd1.regid==target.regid)temp->opd1=new;
                if(temp->opd2.optype==OPreg && temp->opd2.regid==target.regid)temp->opd2=new;
                break;
            }
            case IRmov:case IRload:{
                if(temp->rst.optype==OPreg && temp->rst.regid==target.regid)return;
                if(temp->opd1.optype==OPreg && temp->opd1.regid==target.regid)temp->opd1=new;//不递归
                break;
            }
            case IRstore:{//都是使用，无定义
                if(temp->opd1.optype==OPreg && temp->opd1.regid==target.regid)temp->opd1=new;
                if(temp->rst.optype==OPreg && temp->rst.regid==target.regid)temp->rst=new;
                break;
            }
            case IRbr:{
                if(temp->rst.optype==OPreg && temp->rst.regid==target.regid)temp->rst=new;
                break;
            }
            case IRarg:case IRreturn:{
                if(temp->opd1.optype==OPreg && temp->opd1.regid==target.regid)temp->opd1=new;
                break;
            }
        }
    }
}

void mov_cleaning(){
    for(int i=0;i<roughbb.funcnum;i++){
        CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
        for(int j=0;j<cfg->blocknum;j++){
            Bblock *curblock=&(cfg->bblock[j]);
            for(int k=curblock->startcode;k<=curblock->endcode;k++){
                Tac *curtac=&(tacset.taccode[k]);
                if(curtac->irop==IRmov){
                    if(curtac->opd1.optype==OPreg && curtac->rst.optype==OPreg)love_kaltsit(curtac,curblock,k+1);
                }
            }
        }
    }
}
