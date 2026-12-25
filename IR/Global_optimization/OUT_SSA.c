#include "Basic_datastructure.h"

extern Roughbb roughbb;
extern Symbolset symbolset;
extern Tacset tacset;
extern Label label;
extern int **all_version_statistics;

Tac *outssa_tac;
int outssa_tacnum=0;

Tac **per_blockphi;
int *block_volume;
int *per_size;

typedef struct Midmov{
    int frontid;
    int backid;
    int labelid;
    Tac *midmovtac;
    int size;
    int volume;
}Midmov;

Tac **per_frontendads;

Midmov *midmov=NULL;
int midmovnum=0;

int ** out_vnset;
int out_vnnum=1;
int tempvregsize=0;

int *out_typeset;

void out_vnconfig(IRoperand opd){
    if(opd.optype==OPreg){
        if(out_vnset[opd.regid][opd.version]==0)out_vnset[opd.regid][opd.version]=out_vnnum++;
    }
}

int out_getvn(IRoperand opd){
    if(opd.optype==OPreg)return out_vnset[opd.regid][opd.version];
    return -1;
}

void sort_mov(int targetblock,IRoperand opd1,IRoperand rst){
    if(per_size[targetblock]>=block_volume[targetblock]){
        block_volume[targetblock]*=2;
        per_blockphi[targetblock]=realloc(per_blockphi[targetblock],sizeof(Tac)*block_volume[targetblock]);
    }
    per_blockphi[targetblock][per_size[targetblock]].irop=IRmov;
    out_vnconfig(opd1);
    per_blockphi[targetblock][per_size[targetblock]].opd1=opd1;
    per_blockphi[targetblock][per_size[targetblock]].opd2.optype=OPnull;
    out_vnconfig(rst);
    per_blockphi[targetblock][per_size[targetblock]].rst=rst;
    per_size[targetblock]++;
}

int check_blockid(int frontid,int backid) {
    for(int i=0;i<midmovnum;i++){
        if(midmov[i].frontid==frontid && midmov[i].backid==backid)return i;
    }
    midmovnum++;
    midmov=realloc(midmov,sizeof(Midmov)*midmovnum);
    Midmov *new=&(midmov[midmovnum-1]);
    new->frontid=frontid;
    new->backid=backid;
    new->volume=10;
    new->midmovtac=malloc(sizeof(Tac)*10);
    new->size=0;

    if(label.labelidx>=label.labelsize){
        label.labelsize*=2;
        label.labelset=realloc(label.labelset,sizeof(int)*label.labelsize);
    }
    new->labelid=label.labelidx++;
    return midmovnum-1;
}

void sort_midmov(int frontblock,int targetblock,IRoperand opd1,IRoperand rst){//加到midmov里，因为有一个问题就是一个phi集可能会创建多个新block
    int midmovid=check_blockid(frontblock,targetblock);
    if(midmov[midmovid].size>=midmov[midmovid].volume){
        midmov[midmovid].volume*=2;
        midmov[midmovid].midmovtac=realloc(midmov[midmovid].midmovtac,sizeof(Tac)*midmov[midmovid].volume);
    }

    Tac temp;
    temp.irop=IRmov;
    temp.opd1=opd1;
    temp.rst=rst;
    temp.opd2.optype=OPnull;
    out_vnconfig(opd1);
    out_vnconfig(rst);
    midmov[midmovid].midmovtac[midmov[midmovid].size++]=temp;
}

void generate_midblock(CFG *cfg,int cfgid,int curblockid,int ads){
    Tac temp;
    temp.irop=IRlabel;
    temp.opd1.optype=OPlabel;
    temp.opd1.data.labelads=midmov[ads].labelid;
    temp.opd2.optype=OPnull;
    temp.rst.optype=OPnull;
    outssa_tac[outssa_tacnum++]=temp;
    label.labelset[midmov[ads].labelid]=outssa_tacnum-1;//新label
    Bblock *frontblock=&(cfg->bblock[midmov[ads].frontid]);//修改前驱的跳转语句，修改前驱的back没有用
    Tac *endtac=per_frontendads[midmov[ads].frontid];//用指针调整
    if(endtac->irop==IRgoto){//事实上来到这的全是br语句
        endtac->opd1.data.labelads=midmov[ads].labelid;
    }
    else if(endtac->irop==IRbr){
        if(endtac->opd1.data.labelads==cfg->bblock[curblockid].blocklabel)endtac->opd1.data.labelads=midmov[ads].labelid;
        if(endtac->opd2.data.labelads==cfg->bblock[curblockid].blocklabel)endtac->opd2.data.labelads=midmov[ads].labelid;
    }
    Tac *cleanset=(Tac*)malloc(sizeof(Tac)*midmov[ads].size);
    int count=0;
    for(int i=0;i<midmov[ads].size;i++){
        Tac curtac=midmov[ads].midmovtac[i];
        if(curtac.opd1.optype==OPconstfloat || curtac.opd1.optype==OPconstint)outssa_tac[outssa_tacnum++]=curtac;
        else if(curtac.opd1.regid==curtac.rst.regid)continue;
        else{
            cleanset[count++]=curtac;//收集干净的源
        }
    }

    bool *ifemit=(bool*)calloc(count,sizeof(bool));
    int curcount=count;
    while(curcount){
        bool iffind=false;
        for(int i=0;i<count;i++){
            if(ifemit[i])continue;
            Tac curtac=cleanset[i];
            int rstvn=out_getvn(curtac.rst);
            bool ifopd1=false;
            for(int j=0;j<count;j++){
                if(ifemit[j])continue;
                int opd1vn=out_getvn(cleanset[j].opd1);
                if(rstvn==opd1vn){
                    ifopd1=true;
                    break;
                }
            }
            if(!ifopd1){//不是的话直接发射
                outssa_tac[outssa_tacnum++]=cleanset[i];
                ifemit[i]=true;
                curcount--;
                iffind=true;
                break;
            }
        }
        if(!iffind){//有环
            int first=-1;
            for(int i=0;i<count;i++){
                if(ifemit[i]==false){
                    first=i;break;
                }
            }
            int *cycle=(int*)calloc(count,sizeof(int));
            int len=0;
            int curvn=out_getvn(cleanset[first].opd1);
            cycle[len++]=curvn;
            while(1){
                int nextvn=-1;
                for(int i=0;i<count;i++){
                    if(ifemit[i])continue;
                    int currstvn=out_getvn(cleanset[i].rst);
                    nextvn=currstvn;
                    break;
                }
                if(nextvn==cycle[0])break;//环结束了
                cycle[len++]=nextvn;
                curvn=nextvn;
            }
            IRoperand temp;
            temp.optype=OPreg;
            temp.regtype=cleanset[first].rst.regtype;
            temp.regid=++tempvregsize;
            roughbb.funcsymbolset[cfgid]->infor.func.vregnum++;
            temp.version=1;
            outssa_tac[outssa_tacnum].irop=IRmov;
            outssa_tac[outssa_tacnum].opd1=cleanset[first].rst;
            outssa_tac[outssa_tacnum].opd2.optype=OPnull;
            outssa_tac[outssa_tacnum].rst=temp;
            outssa_tacnum++;
            for(int i=0;i<len;i++){
                int rstvn=cycle[i];
                int opd1vn=cycle[(i+1)%len];
                for (int j=0;j<count;j++) {
                    if(!ifemit[j] && out_getvn(cleanset[j].rst)==rstvn && out_getvn(cleanset[j].opd1)==opd1vn){
                        outssa_tac[outssa_tacnum++]=cleanset[j];
                        ifemit[j]=true;
                        break;
                    }
                }
            }
            IRoperand lastrst;
            for(int i=0;i<count;i++){
                if(out_getvn(cleanset[i].rst)==cycle[len-1]){
                    lastrst=cleanset[i].rst;
                    break;
                }
            }
            outssa_tac[outssa_tacnum].irop=IRmov;
            outssa_tac[outssa_tacnum].opd1=temp;
            outssa_tac[outssa_tacnum].opd2.optype=OPnull;
            outssa_tac[outssa_tacnum].rst=lastrst;
            outssa_tacnum++;
            curcount-=len;
        }
    }
    free(cleanset);
    outssa_tac[outssa_tacnum].irop=IRgoto;
    outssa_tac[outssa_tacnum].opd1.optype=OPlabel;
    outssa_tac[outssa_tacnum].opd1.data.labelads=cfg->bblock[curblockid].blocklabel;
    outssa_tac[outssa_tacnum].opd2.optype=OPnull;
    outssa_tac[outssa_tacnum].rst.optype=OPnull;
    outssa_tacnum++;
}

int ifhavemid(int curblockid){
    for(int i=0;i<midmovnum;i++){
        if(midmov[i].backid==curblockid)return i;
    }
    return -1;
}

void add_movtac(int cfgid,CFG *cfg,int curblockid){
    Bblock *curblock=&(cfg->bblock[curblockid]);
    for(int i=0;i<midmovnum;i++){
        if(midmov[i].backid==curblockid){
            generate_midblock(cfg,cfgid,curblockid,i);
        }
    }

    int gotobrcode=-1;
    for(int i=curblock->endcode;i>=curblock->startcode;i--){
        Tac curtac=tacset.taccode[i];
        if(curtac.irop==IRreturn || curtac.irop==IRgoto || curtac.irop==IRbr){
            gotobrcode=i;
            break;
        }
    }
    for(int i=curblock->startcode;i<=curblock->endcode;i++){
        if(i==gotobrcode)continue;
        Tac curtac=tacset.taccode[i];
        outssa_tac[outssa_tacnum++]=curtac;
    }
    Tac *cleanset=(Tac*)malloc(sizeof(Tac)*per_size[curblockid]);
    int count=0;
    for(int i=0;i<per_size[curblockid];i++){
        Tac curtac=per_blockphi[curblockid][i];
        if(curtac.opd1.optype==OPconstfloat || curtac.opd1.optype==OPconstint)outssa_tac[outssa_tacnum++]=curtac;
        else if(curtac.opd1.regid==curtac.rst.regid)continue;
        else{
            cleanset[count++]=curtac;
        }
    }
    bool *ifemit=(bool*)calloc(count,sizeof(bool));
    int curcount=count;
    while(curcount){
        bool iffind=false;
        for(int i=0;i<count;i++){
            if(ifemit[i])continue;
            Tac curtac=cleanset[i];
            int rstvn=out_getvn(curtac.rst);
            bool ifopd1=false;
            for(int j=0;j<count;j++){
                if(ifemit[j])continue;
                int opd1vn=out_getvn(cleanset[j].opd1);
                if(rstvn==opd1vn){
                    ifopd1=true;
                    break;
                }
            }
            if(!ifopd1){//不是的话直接发射
                outssa_tac[outssa_tacnum++]=cleanset[i];
                ifemit[i]=true;
                curcount--;
                iffind=true;
                break;
            }
        }
        if(!iffind){//有环
            int first=-1;
            for(int i=0;i<count;i++){
                if(ifemit[i]==false){
                    first=i;break;
                }
            }
            int *cycle=(int*)calloc(count,sizeof(int));
            int len=0;
            int curvn=out_getvn(cleanset[first].opd1);
            cycle[len++]=curvn;
            while(1){
                int nextvn=-1;
                for(int i=0;i<count;i++){
                    if(ifemit[i])continue;
                    int currstvn=out_getvn(cleanset[i].rst);
                    nextvn=currstvn;
                    break;
                }
                if(nextvn==cycle[0])break;//环结束了
                cycle[len++]=nextvn;
                curvn=nextvn;
            }
            IRoperand temp;
            temp.optype=OPreg;
            temp.regtype=cleanset[first].rst.regtype;
            temp.regid=++tempvregsize;
            roughbb.funcsymbolset[cfgid]->infor.func.vregnum++;
            temp.version=1;
            outssa_tac[outssa_tacnum].irop=IRmov;
            outssa_tac[outssa_tacnum].opd1=cleanset[first].rst;
            outssa_tac[outssa_tacnum].opd2.optype=OPnull;
            outssa_tac[outssa_tacnum].rst=temp;
            outssa_tacnum++;
            for(int i=0;i<len;i++){
                int rstvn=cycle[i];
                int opd1vn=cycle[(i+1)%len];
                for (int j=0;j<count;j++) {
                    if(!ifemit[j] && out_getvn(cleanset[j].rst)==rstvn && out_getvn(cleanset[j].opd1)==opd1vn){
                        outssa_tac[outssa_tacnum++]=cleanset[j];
                        ifemit[j]=true;
                        break;
                    }
                }
            }
            IRoperand lastrst;
            for(int i=0;i<count;i++){
                if(out_getvn(cleanset[i].rst)==cycle[len-1]){
                    lastrst=cleanset[i].rst;
                    break;
                }
            }
            outssa_tac[outssa_tacnum].irop=IRmov;
            outssa_tac[outssa_tacnum].opd1=temp;
            outssa_tac[outssa_tacnum].opd2.optype=OPnull;
            outssa_tac[outssa_tacnum].rst=lastrst;
            outssa_tacnum++;
            curcount-=len;
        }
    }
    free(cleanset);
    if(gotobrcode!=-1){
        outssa_tac[outssa_tacnum++]=tacset.taccode[gotobrcode];
        //这一句原本是用来记录此时的tac指令的，如果我们采用tac指针去调整的话，那么这里只能复制指针过去
        per_frontendads[curblockid]=&(outssa_tac[outssa_tacnum-1]);
        // per_frontendads[curblockid]=outssa_tacnum-1;//显然初始块是没有前驱的
    }
}

void eliminate_phi(CFG *cfg,Bblock *curblock,int curblockid,Phiset *curphiset){
    for(int i=0;i<curphiset->phinum;i++){
        phi *curphi=&(curphiset->phicode[i]);
        if(curphi->phiid.optype==OPreg){
            if(out_typeset[curphi->phiid.regid]==0)curphi->phiid.regtype=regint;
            else if(out_typeset[curphi->phiid.regid]==1)curphi->phiid.regtype=regfloat;
        }
        // if(curphi->phiid.optype==OPreg){
        //     for(int j=0;j<curblock->frontnum;j++){
        //         IRoperand *arg=&curphi->argset[j];
        //         if(arg->optype==OPreg&&arg->regtype!=regvoid){
        //             curphi->phiid.regtype=arg->regtype;
        //             break;
        //         }
        //         else if(arg->optype==OPconstint){
        //             curphi->phiid.regtype=regint;
        //             break;
        //         }
        //         else if(arg->optype==OPconstfloat){
        //             curphi->phiid.regtype=regfloat;
        //             break;
        //         }
        //     }
        // }
        if(curphi->argset){
            for(int j=0;j<curblock->frontnum;j++){
                if(curphi->argset[j].optype!=OPnull){
                    int curfrontid=curblock->front[j];
                    Bblock *frontblock=&(cfg->bblock[curfrontid]);

    //                 printf("phi %d: arg[%d] = reg%d, front label = %d\n",
    //    i, j,curphi->argset[j].regid, cfg->bblock[curblock->front[j]].blocklabel);
                    Tac *lasttac=&(tacset.taccode[frontblock->endcode]); // 前驱块的末指令
                    bool reachable=false;
                    if(lasttac->irop==IRgoto){
                        if(lasttac->opd1.data.labelads==curblock->blocklabel)reachable=true;
                    }
                    else if(lasttac->irop==IRbr){
                        if(lasttac->opd1.data.labelads==curblock->blocklabel || lasttac->opd2.data.labelads==curblock->blocklabel)reachable=true;
                    }
                    else if(lasttac->irop==IRreturn)reachable=false;
                    else reachable=true;
                    if(!reachable)continue;
                    if(cfg->bblock[curfrontid].backnum>1){//需要中继块
    //                     printf("phi %d: arg[%d] = reg%d, front label = %d\n",
    //    i, j,curphi->argset[j].regid, cfg->bblock[curblock->front[j]].blocklabel);
                        sort_midmov(curfrontid,curblockid,curphi->argset[j],curphi->phiid);
                    }
                    else sort_mov(curfrontid,curphi->argset[j],curphi->phiid);
                }
            }
        }
    }
    for(int i=0;i<curphiset->phinum;i++)free(curphiset->phicode[i].argset);
    free(curblock->phiset.phicode);
    curblock->phiset.phinum=0;
    curblock->phiset.phicode=NULL;
}

void outssa_init(int cfgid,CFG *cfg,int vregsize,int localidx,int phinum){
    out_vnset=(int**)malloc(sizeof(int*)*(vregsize+localidx));
    for(int j=0;j<vregsize+localidx;j++)out_vnset[j]=(int*)calloc(all_version_statistics[cfgid][j],sizeof(int));
    out_vnnum=1;
        
    per_blockphi=(Tac**)malloc(sizeof(Tac*)*(cfg->blocknum));
    per_frontendads=(Tac**)malloc(cfg->blocknum*sizeof(Tac*));

    for(int i=0;i<cfg->blocknum;i++){
        Bblock *curblock=&(cfg->bblock[i]);
        Tac *endtac=&(tacset.taccode[curblock->endcode]);
        per_frontendads[i]=endtac;
    }

    block_volume=(int*)malloc(sizeof(int)*(cfg->blocknum));
    memset(block_volume,10,sizeof(int)*(cfg->blocknum));
    for(int j=0;j<cfg->blocknum;j++){
        per_blockphi[j]=(Tac*)malloc(sizeof(Tac)*block_volume[j]);
    }
    per_size=(int*)calloc(cfg->blocknum,sizeof(int));

    midmovnum=0;
    midmov=NULL;

    out_typeset=(int*)malloc(sizeof(int)*(vregsize+localidx));
    memset(out_typeset,-1,sizeof(int)*(vregsize+localidx));
    for(int i=0;i<cfg->blocknum;i++){
        Bblock *curblock=&(cfg->bblock[i]);
        for(int j=curblock->startcode;j<=curblock->endcode;j++){
            Tac *curtac=&(tacset.taccode[j]);
            if(curtac->rst.optype==OPreg){
                if(curtac->rst.regtype==regint)out_typeset[curtac->rst.regid]=0;
                else if(curtac->rst.regtype==regfloat)out_typeset[curtac->rst.regid]=1;
            }
        }
    }
}

void outssa_free(CFG *cfg,int vregsize,int localidx){
    for(int j=0;j<cfg->blocknum;j++){
        free(per_blockphi[j]);
    }
    free(per_blockphi);
    free(per_frontendads);
    free(per_size);
    free(block_volume);
    if(midmov){
        for(int i=0;i<midmovnum;i++)free(midmov[i].midmovtac);
        free(midmov);
    }
    for(int j=0;j<vregsize+localidx;j++)free(out_vnset[j]);
    free(out_vnset);

    free(out_typeset);
}

void OUT_SSA(){
    int phinum=0;
    int blocknum=0;
    for(int i=0;i<roughbb.funcnum;i++){
        CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
        blocknum+=cfg->blocknum;
        for(int j=0;j<cfg->blocknum;j++){
            Bblock *curblock=&(cfg->bblock[j]);
            Phiset *curphiset=&(curblock->phiset);
            phinum+=(curphiset->phinum)*(curblock->frontnum);
        }
    }
    outssa_tac=(Tac*)malloc(sizeof(Tac)*(tacset.codenum+phinum+blocknum*2));
    for(int i=0;i<roughbb.funcnum;i++){
        CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
        int vregsize=roughbb.funcsymbolset[i]->infor.func.vregnum;
        int localidx=roughbb.funcsymbolset[i]->infor.func.localnum;
        tempvregsize=vregsize+localidx;

        outssa_init(i,cfg,vregsize,localidx,phinum);

        for(int j=0;j<cfg->blocknum;j++){
            Bblock *curblock=&(cfg->bblock[j]);
            Phiset *curphiset=&(curblock->phiset);
            eliminate_phi(cfg,curblock,j,curphiset);
        }

        for(int j=0;j<cfg->blocknum;j++){
            add_movtac(i,cfg,j);
        }
        outssa_free(cfg,vregsize,localidx);
        free(all_version_statistics[i]);
    }

    Tac *temp=tacset.taccode;
    tacset.taccode=outssa_tac;
    free(temp);
    free(all_version_statistics);
    tacset.codenum=outssa_tacnum;

    for(int i=0;i<tacset.codenum;i++){
        if(tacset.taccode[i].irop==IRlabel){
            int cur=tacset.taccode[i].opd1.data.labelads;
            label.labelset[cur]=i;
        }
    }
}