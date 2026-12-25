#include "Basic_datastructure.h"
extern Roughbb roughbb;
extern Symbolset symbolset;
extern Tacset tacset;
extern Label label;
Tac *newtacset=NULL;
int newcodenum=0;

typedef struct Vector{
    unsigned int *vector;
    int vsize;
}Vector;//由于是分析的一点，还是做一个独立的数据结构比较好
//liveout(final)=null;liveout(n)= ALL(n->) uevar(n->) || liveout(n->) && !varkill(n->);
Vector* Initvector(int size){
    Vector *temp=(Vector*)malloc(sizeof(Vector));
    temp->vsize=size;
    int num=(size+31)/32;
    temp->vector=(unsigned int*)calloc(num,sizeof(unsigned int));
    return temp;
}

int iflocalvar_notargarray(IRoperand opd){
    if(opd.optype==OPvar){
        if(symbolset.sets[opd.data.symbolads].infor.var.isparam && symbolset.sets[opd.data.symbolads].type.ndim)return 0;
        if(symbolset.sets[opd.data.symbolads].infor.var.ifglobal==false)return 1;
    }
    return 0;
}

int iflocalarray(int curcodeid,Tac curcode,Bblock curblock,int vregsize){
    int curreg=curcode.opd1.regid;
    for(int i=curcodeid-1;i>=curblock.startcode;i--){
        Tac tempcode=tacset.taccode[i];
        if(tempcode.rst.optype==OPreg && tempcode.rst.regid==curreg){
            if(tempcode.irop==IRads){
                if(tempcode.opd1.optype==OPvar){
                    if(iflocalvar_notargarray(tempcode.opd1)){
                        int idx=symbolset.sets[tempcode.opd1.data.symbolads].infor.var.localid;
                        return vregsize+idx;
                    }
                    return -1;
                }
                else return -1;
            }
        }
    }
    return -1;
}

void addinvector(Vector *temp,int reg){
    int index=reg>>5;
    temp->vector[index]|=(1u<<(reg&31));//reg按位与，高位默认0
}

void moveoutvector(Vector *temp,int reg){
    int index=reg>>5;
    temp->vector[index]&=~(1u<<(reg&31));
}

void vunion(Vector *tempa,Vector *tempb,Vector *an){
    int index=(tempa->vsize+31)/32;
    for(int i=0;i<index;i++)an->vector[i]=(tempa->vector[i] | tempb->vector[i]);
}

void vintersect(Vector *tempa,Vector *tempb,Vector *an){//简化一下，默认tempb要进行非操作
    int index=(tempa->vsize+31)/32;
    for(int i=0;i<index;i++)an->vector[i]=(tempa->vector[i] & (~tempb->vector[i]));
}

int ifkilled(Vector *temp,int reg){
    int index=reg>>5;
    return temp->vector[index]>>(reg&31)&1u;//如果是1返回1,0返回0，可以用来做输出
}

void addue(IRoperand opd,Vector *curkill,Vector *curue){
    if(opd.optype==OPreg){
        int id=opd.regid;
        if(!ifkilled(curkill,id))addinvector(curue,id);//因为被杀死不会向后流出，使用应保证不被杀死，这仍然依靠后向传播
        // printf("addinue:%d\n",id);
    }
}

void addkill(IRoperand opd,Vector *curkill){
    if(opd.optype==OPreg){
        int id=opd.regid;
        addinvector(curkill,id);//分析使用情况，应该在知晓是否被杀死的情况
        // printf("addinkill:%d\n",id);
    }
}

void addcurlive(IRoperand opd,Vector *curlive,int vregsize){
    if(opd.optype==OPreg){
        int id=opd.regid;
        addinvector(curlive,id);//分析使用情况，应该在知晓是否被杀死的情况
    }
    else if(opd.optype==OPvar && symbolset.sets[opd.data.symbolads].infor.var.ifglobal==false){
        // printf("name:        4444       %s\n",symbolset.sets[opd.data.symbolads].symname);
        int id=symbolset.sets[opd.data.symbolads].infor.var.localid;
        addinvector(curlive,id+vregsize);
    }
}

void moveoutlive(IRoperand rst,Vector *curlive,int vregsize){
    if(rst.optype==OPreg){
        int id=rst.regid;
        moveoutvector(curlive,id);
    }
    else if(rst.optype==OPvar){
        int id=symbolset.sets[rst.data.symbolads].infor.var.localid;
        addinvector(curlive,id+vregsize);
    }
}

void addlocalvar_ue(IRoperand opd,int vregsize,Vector *vec,Vector *varkill){
    if(opd.optype==OPvar){
        int idx=symbolset.sets[opd.data.symbolads].infor.var.localid;
        int reg=vregsize+idx;
        if(!ifkilled(varkill,vregsize+idx))addinvector(vec,vregsize+idx);
    }
}

void addlocalvar(IRoperand opd,int vregsize,Vector *vec){
    if(opd.optype==OPvar){
        int idx=symbolset.sets[opd.data.symbolads].infor.var.localid;
        addinvector(vec,vregsize+idx);
    }
}
//运算类(包含条件运算)，两个操作数是使用，结果是定义
//load,会把变量的值加载到vreg，此时opd1是使用，rst是定义
//store，不会带第二个操作数，即使是数组也提前算好地址，因此opd1是使用，rst也是使用
//ads,操作数是使用，rst是定义，注意，基地址也可能是寄存器，数组形式的会把基地址load到寄存器
//param，操作数是形参编号，rst是定义
//mov，opd1是使用，rst是定义
//goto，label控制流，不产生寄存器
//br，rst是条件，作为使用
//call，rst是定义
//arg，opd1是使用
//return，opd1是使用
void calculate_ue_kill(Bblock curblock,Vector *curue,Vector *curkill,int vregsize){
    int start=curblock.startcode;
    int end=curblock.endcode;
    for(int i=start;i<=end;i++){
        Tac code=tacset.taccode[i];
        switch(code.irop){
            case IRadd:case IRmul:case IRsub:case IRdiv:case IRmod:case IRequal:case IRnequal:
            case IRless:case IRmore:case IRlequal:case IRmequal://这类计算不会用到局部变量
            addue(code.opd1,curkill,curue);
            addue(code.opd2,curkill,curue);
            addkill(code.rst,curkill);
            break;
            case IRmemset:
            if(iflocalvar_notargarray(code.opd1))addlocalvar_ue(code.opd1,vregsize,curue,curkill);
            addue(code.opd2,curkill,curue);
            break;
            case IRload:
            if(code.opd1.optype==OPvar){
                if(iflocalvar_notargarray(code.opd1))addlocalvar_ue(code.opd1,vregsize,curue,curkill);
            }
            else if(code.opd1.optype==OPreg)addue(code.opd1,curkill,curue);
            addkill(code.rst,curkill);
            break;
            case IRstore:
            addue(code.rst,curkill,curue);
            if(code.opd1.optype==OPvar){
                if(iflocalvar_notargarray(code.opd1))addlocalvar_ue(code.opd1,vregsize,curue,curkill);
            }
            else if(code.opd1.optype==OPreg)addue(code.opd1,curkill,curue);
            break;
            case IRads:
            if(code.opd1.optype==OPvar){
                if(iflocalvar_notargarray(code.opd1))addlocalvar_ue(code.opd1,vregsize,curue,curkill);
            }
            else if(code.opd1.optype==OPreg)addue(code.opd1,curkill,curue);
            addue(code.opd2,curkill,curue);
            addkill(code.rst,curkill);
            break;//opd2是偏移量
            case IRparam:addkill(code.rst,curkill);break;
            case IRmov:addue(code.opd1,curkill,curue);addkill(code.rst,curkill);break;
            case IRgoto:case IRlabel:break;
            case IRbr:addue(code.rst,curkill,curue);break;
            case IRcall:addkill(code.rst,curkill);break;
            case IRarg:
            if(code.opd1.optype==OPvar){
                if(iflocalvar_notargarray(code.opd1))addlocalvar_ue(code.opd1,vregsize,curue,curkill);
            }
            else if(code.opd1.optype==OPreg)addue(code.opd1,curkill,curue);
            break;
            case IRreturn:addue(code.opd1,curkill,curue);break;
            default:break;
        }
    }
}

int ifnotsame(Vector *tempa,Vector *tempb){
    int flag=0;
    int index=(tempa->vsize+31)/32;
    for(int i=0;i<index;i++){
        if(tempa->vector[i]!=tempb->vector[i]){
            flag=1;
            break;
        }
    }
    return flag;
}

int iflive(IRoperand opd,Vector *temp,int vregsize){
    if(opd.optype==OPreg){
        int reg=opd.regid;
        int index=reg>>5;
        return temp->vector[index]>>(reg&31)&1u;
    }
    else if(opd.optype==OPvar){
        int idx=symbolset.sets[opd.data.symbolads].infor.var.localid;
        int ads=idx+vregsize;
        int index=ads>>5;
        return temp->vector[index]>>(ads&31)&1u;
    }
}

void copy(Vector *liveout,Vector *templive){
    for(int i=0;i<(liveout->vsize+31)/32;i++){
        templive->vector[i]=liveout->vector[i];
    }
}

void init0_live(Vector *templive){
    for(int i=0;i<(templive->vsize+31)/32;i++){
        templive->vector[i]=0;
    }
}

void dfs(int id,int *visited,CFG *cfg,int *order,int *index){
    visited[id]=1;
    for(int i=0;i<cfg->bblock[id].backnum;i++){
        int backblockid=cfg->bblock[id].back[i];
        if(!visited[backblockid]){
            dfs(backblockid,visited,cfg,order,index);
        }
    }
    order[(*index)++]=id;
}

void liveness_analysis(CFG *cfg,int vregsize,int localidx,Vector **liveout){
    Vector **UEvar=(Vector**)malloc(sizeof(Vector*)*(cfg->blocknum));
    Vector **Varkill=(Vector**)malloc(sizeof(Vector*)*(cfg->blocknum));
    for(int i=0;i<cfg->blocknum;i++){
        liveout[i]=Initvector(vregsize+localidx);
        UEvar[i]=Initvector(vregsize+localidx);
        Varkill[i]=Initvector(vregsize+localidx);
    }//initializing set
    for(int i=0;i<cfg->blocknum;i++){
        Bblock curblock=cfg->bblock[i];
        calculate_ue_kill(curblock,UEvar[i],Varkill[i],vregsize);//提前算好,因为是固定的
        // printf("uevarid%d:",i);
        // for(int k=0;k<vregsize+localidx;k++)printf("%d",ifkilled(UEvar[i],k));
        // printf("\n");
        // printf("varkillid%d:",i);
        // for(int k=0;k<vregsize+localidx;k++)printf("%d",ifkilled(Varkill[i],k));
        // printf("\n");
    }
//不能用逆拓扑，因为会有循环破坏拓扑结构，使用dfs，保证计算该点时，它的back的liveout一定是更新过的
//liveout(final)=null;liveout(n)= ALL(n->) uevar(n->) || liveout(n->) && !varkill(n->);
    int *order=(int*)calloc(cfg->blocknum,sizeof(int));
    int *visited=(int*)calloc(cfg->blocknum,sizeof(int));
    int index=0;
    dfs(0,visited,cfg,order,&index);
    free(visited);
    int endflag=1;
    Vector *tempinter=Initvector(vregsize+localidx);
    Vector *templive=Initvector(vregsize+localidx);
    while(endflag){
        endflag=0;
        for(int i=0;i<index;i++){
            init0_live(templive);
            for(int j=0;j<cfg->bblock[order[i]].backnum;j++){
                int backid=cfg->bblock[order[i]].back[j];
                vintersect(liveout[backid],Varkill[backid],tempinter);
                vunion(UEvar[backid],tempinter,tempinter);
                vunion(templive,tempinter,templive);
            }
            if(ifnotsame(templive,liveout[order[i]])){
                endflag=1;
                copy(templive,liveout[order[i]]);
            }
        }        
    }
    // for(int j=0;j<cfg->blocknum;j++){
    //     printf("liveoutid%d:",j);
    //      for(int k=0;k<vregsize;k++)printf("%d",ifkilled(liveout[j],k));
    //     printf("\n");
    // }  
    free(order);
    free(tempinter->vector);
    free(tempinter);
    free(templive->vector);
    free(templive);
    for(int i=0;i<cfg->blocknum;i++){
        free(UEvar[i]->vector);
        free(UEvar[i]);
        free(Varkill[i]->vector);
        free(Varkill[i]);
    }
    free(UEvar);
    free(Varkill);
}
//删除原则：删除的寄存器涉及到了定义
//删除的code不涉及控制流(if,return等)，不涉及内存
//死代码删除依据：对于一个liveout，后向遍历，遇到定义分析其活性，如果是死的，说明这条定义没有流向后面，删除
//如果是活的，保留，更新curlive(让它变死，说明定义前的值没有继续传播，删除)，同时加入使用变量到curlive，继续后向
//为什么要加入使用变量呢，是这样的，它可能在后面会被定义，会提前被删除，但是他实际上属于uevar

void update_tacset(Tac *tempset,int curcodenum){
    for(int i=curcodenum-1;i>=0;i--){
        newcodenum++;
        newtacset[newcodenum-1]=tempset[i];
    }
}

void module_ddc(CFG *cfg,Vector **liveout,int vregsize,int localidx){
    for(int i=0;i<cfg->blocknum;i++){
        Tac *tempset=(Tac*)malloc(sizeof(Tac)*(cfg->bblock[i].endcode-cfg->bblock[i].startcode+1));
        int curcodenum=0;
        label.labelset[cfg->bblock[i].blocklabel]=newcodenum;
        Bblock curblock=cfg->bblock[i];
        Vector *curlive=Initvector(vregsize+localidx);
        copy(liveout[i],curlive);
        for(int j=curblock.endcode;j>=curblock.startcode;j--){
            Tac curcode=tacset.taccode[j];
            switch(curcode.irop){
                case IRmemset:
                if(iflocalvar_notargarray(curcode.opd1)){
                    if(iflive(curcode.opd1,curlive,vregsize)){
//                        moveoutlive(curcode.opd1,curlive,vregsize);
                        curcodenum++;
                        tempset[curcodenum-1]=curcode;
                    }
                    else;
                }
                break;
                case IRload:
                if(curcode.rst.optype==OPreg){
                    if(iflive(curcode.rst,curlive,vregsize)){
                        moveoutlive(curcode.rst,curlive,vregsize);
                        if(curcode.opd1.optype==OPvar){
                            if(iflocalvar_notargarray(curcode.opd1))addcurlive(curcode.opd1,curlive,vregsize);
                        }
                        else if(curcode.opd1.optype==OPreg){
                            addcurlive(curcode.opd1,curlive,vregsize);
                            int arrayidx=iflocalarray(j,curcode,curblock,vregsize);
                            if(arrayidx>-1){
                                IRoperand virtual;
                                virtual.optype=OPreg;
                                virtual.regid=arrayidx;
                                addcurlive(virtual,curlive,vregsize);
                            }
                        }
                        curcodenum++;
                        tempset[curcodenum-1]=curcode;
                    }
                    else;
                }
                else{
                    curcodenum++;
                    tempset[curcodenum-1]=curcode;
                }
                break;
                case IRstore:
                if(iflocalvar_notargarray(curcode.opd1)){//首先，处理他是局部变量的情况
                    if(iflive(curcode.opd1,curlive,vregsize)){
//                        moveoutlive(curcode.opd1,curlive,vregsize);
                        addcurlive(curcode.rst,curlive,vregsize);
                        curcodenum++;
                        tempset[curcodenum-1]=curcode;
                    }
                    else;
                }
                else if(curcode.opd1.optype==OPreg){//基地址本身是寄存器，此时需要查询这是不是局部数组
                    int arrayidx=iflocalarray(j,curcode,curblock,vregsize);
                    if(arrayidx>-1){
                        IRoperand virtual;
                        virtual.optype=OPreg;
                        virtual.regid=arrayidx;
                        //if(arrayidx==vregsize)printf("it is a:%d           %d",arrayidx,iflive(virtual,curlive,vregsize));
                        if(iflive(virtual,curlive,vregsize)){
//                            moveoutlive(virtual,curlive,vregsize);
                            addcurlive(curcode.opd1,curlive,vregsize);
                            addcurlive(curcode.rst,curlive,vregsize);
                            curcodenum++;
                            tempset[curcodenum-1]=curcode;
                        }
                    }
                    else{
                        addcurlive(curcode.opd1,curlive,vregsize);
                        addcurlive(curcode.rst,curlive,vregsize);
                        curcodenum++;
                        tempset[curcodenum-1]=curcode;
                    }
                }
                else{
                    addcurlive(curcode.rst,curlive,vregsize);
                    curcodenum++;
                    tempset[curcodenum-1]=curcode;
                }
                break;
                case IRads:
                if(curcode.rst.optype==OPreg){
                    if(iflive(curcode.rst,curlive,vregsize)){
                        moveoutlive(curcode.rst,curlive,vregsize);
                        if(curcode.opd1.optype==OPreg)addcurlive(curcode.opd1,curlive,vregsize);
                        else if(curcode.opd1.optype==OPvar && iflocalvar_notargarray(curcode.opd1))addcurlive(curcode.opd1,curlive,vregsize);
                        if(curcode.opd2.optype==OPreg)addcurlive(curcode.opd2,curlive,vregsize);
                        curcodenum++;
                        tempset[curcodenum-1]=curcode;
                    }
                    else;
                }
                break;
                case IRparam:
                moveoutlive(curcode.rst,curlive,vregsize);
                curcodenum++;
                tempset[curcodenum-1]=curcode;
                break;
                case IRgoto:
                curcodenum++;
                tempset[curcodenum-1]=curcode;
                break;
                case IRbr:
                addcurlive(curcode.rst,curlive,vregsize);
                curcodenum++;
                tempset[curcodenum-1]=curcode;
                break;
                case IRlabel:
                curcodenum++;
                tempset[curcodenum-1]=curcode;
                break;
                case IRcall:
                moveoutlive(curcode.rst,curlive,vregsize);
                curcodenum++;
                tempset[curcodenum-1]=curcode;
                break;
                case IRarg:
                // if(curcode.opd1.optype==OPvar){
                //     printf("name:               %s\n",symbolset.sets[curcode.opd1.data.symbolads].symname);
                //     printf("              %d\n",symbolset.sets[curcode.opd1.data.symbolads].infor.var.localid);
                //     if(symbolset.sets[curcode.opd1.data.symbolads].infor.var.localid==0)printf("%s\n",symbolset.sets[curcode.opd1.data.symbolads].symname);
                // }
                addcurlive(curcode.opd1,curlive,vregsize);
                //printf("live????%d\n",iflive(curcode.opd1,curlive,vregsize));
                curcodenum++;
                tempset[curcodenum-1]=curcode;
                break;
                case IRreturn:
                addcurlive(curcode.opd1,curlive,vregsize);
                curcodenum++;
                tempset[curcodenum-1]=curcode;
                break;
                case IRsub:case IRadd:case IRmul:case IRdiv:case IRmod:case IRequal:case IRnequal:case IRless:
                case IRmore:case IRlequal:case IRmequal:
                if(curcode.rst.optype==OPreg){
                    if(iflive(curcode.rst,curlive,vregsize)){//如果真的在curlive，也就是说被重定义了
                        moveoutlive(curcode.rst,curlive,vregsize);
                        addcurlive(curcode.opd1,curlive,vregsize);
                        addcurlive(curcode.opd2,curlive,vregsize);
                        curcodenum++;
                        tempset[curcodenum-1]=curcode;
                    }
                    else;//被删除
                }
                else{
                    curcodenum++;
                    tempset[curcodenum-1]=curcode;
                }
                break;
                case IRmov:
                if(curcode.rst.optype==OPreg){
                    if(iflive(curcode.rst,curlive,vregsize)){
                        moveoutlive(curcode.rst,curlive,vregsize);
                        addcurlive(curcode.opd1,curlive,vregsize);
                        curcodenum++;
                        tempset[curcodenum-1]=curcode;
                        break;
                    }
                    else break;
                }
                else{
                    curcodenum++;
                    tempset[curcodenum-1]=curcode;
                    break;
                }
                default:break;
            }
        }
        free(curlive->vector);
        free(curlive);
        cfg->bblock[i].startcode=newcodenum;
        update_tacset(tempset,curcodenum);
        free(tempset);
        cfg->bblock[i].endcode=newcodenum-1;
    }
}

void active_analysis(){
    newcodenum=0;
    newtacset=NULL;//多次循环必要的初始化，不要忘记了
    newtacset=(Tac*)malloc(sizeof(Tac)*(tacset.codenum));
    for(int i=0;i<roughbb.funcnum;i++){
        CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
        int vregsize=roughbb.funcsymbolset[i]->infor.func.vregnum;
        int localidx=roughbb.funcsymbolset[i]->infor.func.localnum;
        Vector **cur=(Vector**)malloc(sizeof(Vector*)*(cfg->blocknum));//liveout集合
        liveness_analysis(cfg,vregsize,localidx,cur);
        module_ddc(cfg,cur,vregsize,localidx);
        roughbb.bbend[i]=newcodenum-1;
        // for(int j=0;j<cfg->blocknum;j++){
        //     printf("liveoutid%d:",j);
        //     for(int k=0;k<vregsize+localidx;k++)printf("%d",ifkilled(cur[j],k));
        //     printf("\n");
        // }
        for(int j=0;j<cfg->blocknum;j++){
            free(cur[j]->vector);
            free(cur[j]);
        }
        free(cur);
    }
    tacset.codenum=newcodenum;
    Tac *temp=tacset.taccode;
    tacset.taccode=newtacset;
    free(temp);
    for(int i=0;i<tacset.codenum;i++){
        if(tacset.taccode[i].irop==IRlabel){
            int cur=tacset.taccode[i].opd1.data.labelads;
            label.labelset[cur]=i;
        }
    }
}

