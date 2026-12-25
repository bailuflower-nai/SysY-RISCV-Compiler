#include "Basic_datastructure.h"

extern Roughbb roughbb;
extern Tacset tacset;
extern Symbolset symbolset;

extern int **all_version_statistics;//用来作为每个函数需要的lattice容量的依据

typedef enum latticetype{
    latop,laconst,labottom
}latticetype;

typedef struct Lattice{
    latticetype vartype;
    IRoperand constvar;
}Lattice;

Lattice **lattice;

typedef enum Worktype{
    woblock,wotac
}Worktype;

typedef struct Worklist{
    Worktype worktype;
    int workid;
}Worklist;

typedef enum usetype{
    ueblock,uetac//用block代替phi，这是worklist设计带来的后果
}usetype;

typedef struct Useinfo{
    usetype type;
    int useid;
}Useinfo;

typedef struct Useset{
    Useinfo *useinfo;
    int volume;
    int size;
}Useset;//这个集合还是很有价值的，需要实时维护

Useset **useset;

Worklist *worklist;
int volume=100;
int head,last;

bool *reachblock;
bool *ifuseinited;

bool *ifblockin;
bool *iftacin;

int **real_fromblock;

void sccpprintiropd(IRoperand temp) {
    char buf[20];
    switch (temp.optype) {
        case OPnull:snprintf(buf, sizeof(buf), "null");break;
        case OPconstint:snprintf(buf, sizeof(buf), "%d", temp.data.constint);break;
        case OPconstfloat:snprintf(buf, sizeof(buf), "%.8f", temp.data.constfloat);break;
        case OPlabel:snprintf(buf, sizeof(buf), "label:%d", temp.data.labelads);break;
        case OPreg:snprintf(buf, sizeof(buf), "reg:%%%d.v%d", temp.regid,temp.version);break;
        case OPvar:snprintf(buf, sizeof(buf), "%s.v%d", symbolset.sets[temp.data.symbolads].symname,temp.version);break;
        default:snprintf(buf, sizeof(buf), "false");
    }
    printf("%-15s", buf);
}

void addintac(int id,int regid,int version){
    if(useset[regid][version].size>=useset[regid][version].volume){
        useset[regid][version].volume*=2;
        useset[regid][version].useinfo=realloc(useset[regid][version].useinfo,sizeof(Useinfo)*(useset[regid][version].volume));
    }
    useset[regid][version].useinfo[useset[regid][version].size].type=uetac;
    useset[regid][version].useinfo[useset[regid][version].size++].useid=id;
}

void addinblock(int id,int regid,int version){
    if(useset[regid][version].size>=useset[regid][version].volume){
        useset[regid][version].volume*=2;
        useset[regid][version].useinfo=realloc(useset[regid][version].useinfo,sizeof(Useinfo)*(useset[regid][version].volume));
    }
    useset[regid][version].useinfo[useset[regid][version].size].type=ueblock;
    useset[regid][version].useinfo[useset[regid][version].size++].useid=id;
}

void pushtac(int id){
    if(last>=volume){
        volume+=100;
        worklist=realloc(worklist,sizeof(Worklist)*volume);
    }
    if(!iftacin[id]){
        iftacin[id]=true;
        worklist[last].workid=id;
        worklist[last].worktype=wotac;
        last++;
    }
}

void pushblock(int id,CFG *curcfg){
    if(last>=volume){
        volume+=100;
        worklist=realloc(worklist,sizeof(Worklist)*volume);
    }
    if(!ifblockin[id]){
        // if(id==1)printf("push               1\n");
        ifblockin[id]=true;
        worklist[last].workid=id;
        worklist[last].worktype=woblock;
        last++;
    }

    int blockid=id;
    if(!ifuseinited[blockid]){
        ifuseinited[blockid]=true;
        for(int j=0;j<curcfg->bblock[blockid].phiset.phinum;j++){
            phi *curphi=&(curcfg->bblock[blockid].phiset.phicode[j]);
            if(curphi->phiid.optype==OPreg)real_fromblock[curphi->phiid.regid][curphi->phiid.version]=blockid;
            if(curphi->argset){
                for(int k=0;k<curcfg->bblock[blockid].frontnum;k++){
                    if(curphi->argset[k].optype==OPreg){
                        addinblock(blockid,curphi->argset[k].regid,curphi->argset[k].version);
                    }
                }
            }
        }
        for(int j=curcfg->bblock[blockid].startcode;j<=curcfg->bblock[blockid].endcode;j++){//已经是全局分析阶段了，直接遍历所有
            Tac *curtac=&(tacset.taccode[j]);//加入use集合，与把常量push进worklist
            if(curtac->irop==IRmov){
                if(curtac->opd1.optype==OPconstfloat || curtac->opd1.optype==OPconstint)pushtac(j);//常量推入
                else if(curtac->opd1.optype==OPreg)addintac(j,curtac->opd1.regid,curtac->opd1.version);//使用
            }
            else if(curtac->irop==IRadd || curtac->irop==IRmul || curtac->irop==IRmod || curtac->irop==IRdiv || curtac->irop==IRsub){
                        if((curtac->opd1.optype==OPconstfloat && curtac->opd2.optype==OPconstfloat) || 
                            (curtac->opd1.optype==OPconstfloat && curtac->opd2.optype==OPconstint) || 
                            (curtac->opd1.optype==OPconstint && curtac->opd2.optype==OPconstint) ||
                            (curtac->opd1.optype==OPconstint && curtac->opd2.optype==OPconstfloat)) {
                            pushtac(j);
                        }
                        if(curtac->opd1.optype==OPreg)addintac(j,curtac->opd1.regid,curtac->opd1.version);
                        if(curtac->opd2.optype==OPreg)addintac(j,curtac->opd2.regid,curtac->opd2.version);
                        if(curtac->rst.optype==OPreg)real_fromblock[curtac->rst.regid][curtac->rst.version]=blockid;
            }
            else if(curtac->irop==IRbr){
                if(curtac->rst.optype==OPconstfloat || curtac->rst.optype==OPconstint)pushtac(j);
                if(curtac->rst.optype==OPreg){
                    addintac(j,curtac->rst.regid,curtac->rst.version);
                    addinblock(blockid,curtac->rst.regid,curtac->rst.version);//这个寄存器改变时需要重新评估状况
                }
            }
            else if(curtac->irop==IRequal || curtac->irop==IRmequal || curtac->irop==IRlequal || 
                curtac->irop==IRnequal || curtac->irop==IRless || curtac->irop==IRmore){
                if(curtac->opd1.optype==OPreg)addintac(j,curtac->opd1.regid,curtac->opd1.version);
                if(curtac->opd2.optype==OPreg)addintac(j,curtac->opd2.regid,curtac->opd2.version);
                if(curtac->rst.optype==OPreg)real_fromblock[curtac->rst.regid][curtac->rst.version]=blockid;
            }
            else if(curtac->irop==IRads){
                if(curtac->opd1.optype==OPreg)addintac(j,curtac->opd1.regid,curtac->opd1.version);
                if(curtac->opd2.optype==OPreg)addintac(j,curtac->opd2.regid,curtac->opd2.version);
                if(curtac->rst.optype==OPreg)real_fromblock[curtac->rst.regid][curtac->rst.version]=blockid;
            }
            else if(curtac->irop==IRarg || curtac->irop==IRreturn){
                if(curtac->opd1.optype==OPreg)addintac(j,curtac->opd1.regid,curtac->opd1.version);
            }
            else if(curtac->irop==IRcall){
                if(lattice[curtac->rst.regid][curtac->rst.version].vartype==latop)lattice[curtac->rst.regid][curtac->rst.version].vartype=labottom;
                pushtac(j);
            }
            else if(curtac->irop==IRload){
                if(lattice[curtac->rst.regid][curtac->rst.version].vartype==latop)lattice[curtac->rst.regid][curtac->rst.version].vartype=labottom;
                pushtac(j);
            }
            else if(curtac->irop==IRparam){
                if(lattice[curtac->rst.regid][curtac->rst.version].vartype==latop)lattice[curtac->rst.regid][curtac->rst.version].vartype=labottom;
                pushtac(j);
            }
        }
    }
        
}

Lattice return_lattice(IRoperand opd){
    Lattice temp;
    if(opd.optype==OPconstfloat || opd.optype==OPconstint){
        temp.vartype=laconst;
        temp.constvar=opd;
    }
    else if(opd.optype==OPreg){
        temp=lattice[opd.regid][opd.version];
    }
    else{
        temp.vartype=labottom;
    }
    return temp;
}

int lattice_same(Lattice old,Lattice new){
    if(old.vartype!=new.vartype)return 0;
    else if(old.vartype==laconst){
        if(old.constvar.optype==OPconstfloat && new.constvar.optype==OPconstint){
            return old.constvar.data.constfloat==new.constvar.data.constint;
        }
        else if(old.constvar.optype==OPconstfloat && new.constvar.optype==OPconstfloat){
            return old.constvar.data.constfloat==new.constvar.data.constfloat;
        }
        else if(old.constvar.optype==OPconstint && new.constvar.optype==OPconstint){
            return old.constvar.data.constint==new.constvar.data.constint;
        }
        else if(old.constvar.optype==OPconstint && new.constvar.optype==OPconstfloat){
            return old.constvar.data.constint==new.constvar.data.constfloat;
        }
    }
    return 1;
}

void push_alluse(IRoperand opd,CFG *cfg){
    for(int i=0;i<useset[opd.regid][opd.version].size;i++){
        if(useset[opd.regid][opd.version].useinfo[i].type==uetac){
            pushtac(useset[opd.regid][opd.version].useinfo[i].useid);
        }
        else if(useset[opd.regid][opd.version].useinfo[i].type==ueblock){
            pushblock(useset[opd.regid][opd.version].useinfo[i].useid,cfg);
        }
    }
}

void phi_condition(phi *curphi,int argnum,int *frontblock,int blockid,CFG *cfg){
    Lattice curarg,result;
    Lattice old=return_lattice(curphi->phiid);
    result.vartype=latop;
    int firtstflag=1;
    if(curphi->argset){
        for(int i=0;i<argnum;i++){
            if(curphi->argset[i].optype==OPreg){
                if(real_fromblock[curphi->argset[i].regid][curphi->argset[i].version]!=-1){
                    if(!reachblock[real_fromblock[curphi->argset[i].regid][curphi->argset[i].version]])continue;
                }
            }
            curarg=return_lattice(curphi->argset[i]);

            if(curarg.vartype==latop){
                continue;//还没分析，但一般不会
            }
            if(firtstflag){
                result=curarg;//第一次分析，初始化
                firtstflag=0;
            }
            else if(curarg.vartype==laconst && result.vartype==laconst){
                if(!lattice_same(curarg,result))result.vartype=labottom;//变量,意味着有不同的常量进入
            }
            else result.vartype=labottom;
        }
        if(result.vartype==latop)return;//保持lattice的单调性，否则会发生振荡
        if(!lattice_same(old,result)){
            lattice[curphi->phiid.regid][curphi->phiid.version]=result;
            pushblock(blockid,cfg);
            push_alluse(curphi->phiid,cfg);
        }
    }
}

IRoperand sccp_calculateconst(IRop irop,IRoperand opd1,IRoperand opd2){
    IRoperand re;
    re.optype=OPnull;
    if(irop==IRadd){
        if(opd1.optype==OPconstint && opd2.optype==OPconstint){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constint+opd2.data.constint;
            }
        else if(opd1.optype==OPconstint && opd2.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=opd1.data.constint+opd2.data.constfloat;
            }
        else if(opd2.optype==OPconstint && opd1.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=opd1.data.constfloat+opd2.data.constint;
            }
        else if(opd2.optype==OPconstfloat && opd1.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=opd1.data.constfloat+opd2.data.constfloat;
            }
        }
    else if(irop==IRsub){
            if(opd1.optype==OPconstint && opd2.optype==OPconstint){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constint-opd2.data.constint;
            }
            else if(opd1.optype==OPconstint && opd2.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=opd1.data.constint-opd2.data.constfloat;
            }
            else if(opd2.optype==OPconstint && opd1.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=opd1.data.constfloat-opd2.data.constint;
            }
            else if(opd2.optype==OPconstfloat && opd1.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=opd1.data.constfloat-opd2.data.constfloat;
            }
        }
    else if(irop==IRmul){
            if(opd1.optype==OPconstint && opd2.optype==OPconstint){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constint*opd2.data.constint;
            }
            else if(opd1.optype==OPconstint && opd2.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=opd1.data.constint*opd2.data.constfloat;
            }
            else if(opd2.optype==OPconstint && opd1.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=opd1.data.constfloat*opd2.data.constint;
            }
            else if(opd2.optype==OPconstfloat && opd1.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=opd1.data.constfloat*opd2.data.constfloat;
            }
        }
    else if(irop==IRdiv){
            if(opd1.optype==OPconstint && opd2.optype==OPconstint){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constint/opd2.data.constint;
            }
            else if(opd1.optype==OPconstint && opd2.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=opd1.data.constint/opd2.data.constfloat;
            }
            else if(opd2.optype==OPconstint && opd1.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=opd1.data.constfloat/opd2.data.constint;
            }
            else if(opd2.optype==OPconstfloat && opd1.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=opd1.data.constfloat/opd2.data.constfloat;
            }
        }
    else if(irop==IRmod){
            if(opd1.optype==OPconstint && opd2.optype==OPconstint){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constint%opd2.data.constint;
            }
            else if(opd1.optype==OPconstfloat && opd1.data.constfloat==0.0){
                re=opd1;
            }
            else if(opd1.optype==OPconstint && opd1.data.constint==0){
                re=opd1;
            }
            else if(opd2.optype==OPconstfloat && opd2.data.constfloat==1.0){
                re.optype=OPconstint;
                re.data.constint=0;
            }
            else if(opd2.optype==OPconstint && opd2.data.constint==1){
                re.optype=OPconstint;
                re.data.constint=0;
            }
        }
    else if(irop==IRless){
        if(opd1.optype==OPconstint && opd2.optype==OPconstint){
                re.optype=OPconstint;
                re.data.constint=(opd1.data.constint<opd2.data.constint)?1:0;
            }
        else if(opd1.optype==OPconstint && opd2.optype==OPconstfloat){
                re.optype=OPconstint;
                re.data.constint=(opd1.data.constint<opd2.data.constfloat)?1:0;
            }
        else if(opd2.optype==OPconstint && opd1.optype==OPconstfloat){
                re.optype=OPconstint;
                re.data.constint=(opd1.data.constfloat<opd2.data.constint)?1:0;
            }
        else if(opd2.optype==OPconstfloat && opd1.optype==OPconstfloat){
                re.optype=OPconstint;
                re.data.constint=(opd1.data.constfloat<opd2.data.constfloat)?1:0;
            }
        }
    else if(irop==IRmore){
        if(opd1.optype==OPconstint && opd2.optype==OPconstint){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constint>opd2.data.constint?1:0;
            }
        else if(opd1.optype==OPconstint && opd2.optype==OPconstfloat){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constint>opd2.data.constfloat?1:0;
            }
        else if(opd2.optype==OPconstint && opd1.optype==OPconstfloat){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constfloat>opd2.data.constint?1:0;
            }
        else if(opd2.optype==OPconstfloat && opd1.optype==OPconstfloat){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constfloat>opd2.data.constfloat?1:0;
            }
        }
    else if(irop==IRequal){
        if(opd1.optype==OPconstint && opd2.optype==OPconstint){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constint==opd2.data.constint?1:0;
            }
        else if(opd1.optype==OPconstint && opd2.optype==OPconstfloat){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constint==opd2.data.constfloat?1:0;
            }
        else if(opd2.optype==OPconstint && opd1.optype==OPconstfloat){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constfloat==opd2.data.constint?1:0;
            }
        else if(opd2.optype==OPconstfloat && opd1.optype==OPconstfloat){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constfloat==opd2.data.constfloat?1:0;
            }
        }
    else if(irop==IRnequal){
        if(opd1.optype==OPconstint && opd2.optype==OPconstint){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constint!=opd2.data.constint?1:0;
            }
        else if(opd1.optype==OPconstint && opd2.optype==OPconstfloat){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constint!=opd2.data.constfloat?1:0;
            }
        else if(opd2.optype==OPconstint && opd1.optype==OPconstfloat){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constfloat!=opd2.data.constint?1:0;
            }
        else if(opd2.optype==OPconstfloat && opd1.optype==OPconstfloat){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constfloat!=opd2.data.constfloat?1:0;
            }
        }
    else if(irop==IRlequal){
        if(opd1.optype==OPconstint && opd2.optype==OPconstint){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constint<=opd2.data.constint?1:0;
            }
        else if(opd1.optype==OPconstint && opd2.optype==OPconstfloat){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constint<=opd2.data.constfloat?1:0;
            }
        else if(opd2.optype==OPconstint && opd1.optype==OPconstfloat){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constfloat<=opd2.data.constint?1:0;
            }
        else if(opd2.optype==OPconstfloat && opd1.optype==OPconstfloat){
                re.optype=OPconstint;
                re.data.constint=opd1.data.constfloat<=opd2.data.constfloat?1:0;
            }
        }
    else if(irop==IRmequal){
        if(opd1.optype==OPconstint && opd2.optype==OPconstint){
                re.optype=OPconstint;
                re.data.constint=(opd1.data.constint>=opd2.data.constint)?1:0;
            }
        else if(opd1.optype==OPconstint && opd2.optype==OPconstfloat){
                re.optype=OPconstint;
                re.data.constint=(opd1.data.constint>=opd2.data.constfloat)?1:0;
            }
        else if(opd2.optype==OPconstint && opd1.optype==OPconstfloat){
                re.optype=OPconstint;
                re.data.constint=(opd1.data.constfloat>=opd2.data.constint)?1:0;
            }
        else if(opd2.optype==OPconstfloat && opd1.optype==OPconstfloat){
                re.optype=OPconstint;
                re.data.constint=(opd1.data.constfloat>=opd2.data.constfloat)?1:0;
            }
        }
    return re;
}

void tac_condition(int tacid,CFG *cfg){
    Tac *curtac=&(tacset.taccode[tacid]);

    if(curtac->rst.optype!=OPreg)return;//不参与分析！
    switch(curtac->irop){
        case IRmov:
        case IRadd: case IRmul: case IRsub: case IRdiv: case IRmod:
        case IRequal: case IRnequal: case IRless: case IRmore:
        case IRlequal: case IRmequal:break;
        default:return;
    }
    Lattice result;
    result.vartype=latop;
    Lattice old=return_lattice(curtac->rst);
    if(curtac->irop==IRmov){
        Lattice temp=return_lattice(curtac->opd1);
        if(temp.vartype==latop){
            return;//传播中止，无法计算新值
        }
        else if(temp.vartype==laconst){
            result=temp;
        }
        else result.vartype=labottom;
        lattice[curtac->rst.regid][curtac->rst.version]=result;
        // sccpprintiropd(curtac->opd1);
        // sccpprintiropd(curtac->rst);
        // printf("\n");
    }
    if(curtac->irop==IRadd || curtac->irop==IRmul || curtac->irop==IRmod || curtac->irop==IRdiv || curtac->irop==IRsub ||
    curtac->irop==IRlequal || curtac->irop==IRmequal || curtac->irop==IRless || curtac->irop==IRmore || curtac->irop==IRequal || 
curtac->irop==IRnequal){
        Lattice tempopd1=return_lattice(curtac->opd1);
        Lattice tempopd2=return_lattice(curtac->opd2);
        if(tempopd1.vartype==latop || tempopd2.vartype==latop){
            return;
        }
        else if(tempopd1.vartype==labottom || tempopd2.vartype==labottom)result.vartype=labottom;
        else if(tempopd1.vartype==laconst && tempopd2.vartype==laconst){
            result.vartype=laconst;
            result.constvar=sccp_calculateconst(curtac->irop,tempopd1.constvar,tempopd2.constvar);
        }
    }

    if(!lattice_same(old,result)){
        lattice[curtac->rst.regid][curtac->rst.version]=result;
        push_alluse(curtac->rst,cfg);
        pushtac(tacid);
    }
}

int check_whichblock(int labelid,CFG *cfg){
    for(int i=0;i<cfg->blocknum;i++){
        if(cfg->bblock[i].blocklabel==labelid)return i;
    }
    return 0;
}

void block_condition(int blockid,CFG *cfg){
    if(!reachblock[blockid]){
        return;
    }
    Bblock *curblock=&(cfg->bblock[blockid]);
    Phiset *curphiset=&(cfg->bblock[blockid].phiset);
    for(int i=0;i<curphiset->phinum;i++){
        phi_condition(&(curphiset->phicode[i]),curblock->frontnum,curblock->front,blockid,cfg);
    }
    for(int i=curblock->startcode;i<=curblock->endcode;i++){
        tac_condition(i,cfg);
    }
    Tac *lasttac=&(tacset.taccode[curblock->endcode]);
    Lattice lastla=return_lattice(lasttac->rst);
    if(lasttac->irop==IRbr){
        int label1=check_whichblock(lasttac->opd1.data.labelads,cfg);
        int label2=check_whichblock(lasttac->opd2.data.labelads,cfg);
        if(lastla.vartype==laconst){
            if((lastla.constvar.optype==OPconstfloat && lastla.constvar.data.constfloat==0.0) || 
               (lastla.constvar.optype==OPconstint && lastla.constvar.data.constint==0)){
                if(reachblock[label2]==false){//原则是只分析一次
                    reachblock[label2]=true;
                    pushblock(label2,cfg);
                }
                // if(reachblock[label1])reachblock[label1]=false;
               }
            else{
                if(reachblock[label1]==false){
                    reachblock[label1]=true;
                    pushblock(label1,cfg);
                }
                // if(reachblock[label2])reachblock[label2]=false;
            }
        }
        else{
            if(reachblock[label1]==false){
                reachblock[label1]=true;
                pushblock(label1,cfg);
            }
            if(reachblock[label2]==false){
                reachblock[label2]=true;
                pushblock(label2,cfg);
            }
        }
    }
    else if(lasttac->irop==IRgoto){
        int label1=check_whichblock(lasttac->opd1.data.labelads,cfg);
        if(reachblock[label1]==false){
            reachblock[label1]=true;
            pushblock(label1,cfg);
        }
    }
}

void traversal_constant(IRoperand old,IRoperand opd,CFG *cfg){//注意，opd是存放在lattice中的新值
    // printf("it is replace: old:");
    // sccpprintiropd(old);
    // printf("   new:");
    // sccpprintiropd(opd);
    // printf("\n");
    int one=old.regid,two=old.version;
    for(int blockid=0;blockid<cfg->blocknum;blockid++){//从0开始是完全可以的，因为这是ssa
        for(int i=0;i<cfg->bblock[blockid].phiset.phinum;i++){
            phi *curphi=&(cfg->bblock[blockid].phiset.phicode[i]);
            if(curphi->argset){
                for(int j=0;j<cfg->bblock[blockid].frontnum;j++){
                    if((curphi->argset[j].optype==OPreg && curphi->argset[j].regid==one && curphi->argset[j].version==two) &&
                       !(curphi->phiid.optype==OPreg && curphi->phiid.regid==one && curphi->phiid.version==two))curphi->argset[j]=opd;
                }
            }
        }
        for(int i=cfg->bblock[blockid].startcode;i<=cfg->bblock[blockid].endcode;i++){
            Tac *temp=&(tacset.taccode[i]);
            if(temp->irop==IRlabel || temp->irop==IRgoto || temp->irop==IRcall || temp->irop==IRparam)continue;
            if(temp->irop==IRadd || temp->irop==IRsub || temp->irop==IRdiv || temp->irop==IRmod || temp->irop==IRmul ||
        temp->irop==IRequal || temp->irop==IRmequal || temp->irop==IRlequal || temp->irop==IRnequal || temp->irop==IRless ||
        temp->irop==IRmore){//其实这些大多是被计算过了的
                if(temp->opd1.optype==OPreg && temp->opd1.regid==one && temp->opd1.version==two)temp->opd1=opd;
                if(temp->opd2.optype==OPreg && temp->opd2.regid==one && temp->opd2.version==two)temp->opd2=opd;
            } 
            else if(temp->irop==IRreturn){
            if(temp->opd1.optype==OPreg && temp->opd1.regid==one && temp->opd1.version==two)temp->opd1=opd;
            }
            else if(temp->irop==IRbr){
                if(temp->rst.optype==OPreg && temp->rst.regid==one && temp->rst.version==two)temp->rst=opd;
            }
            else if(temp->irop==IRads){
                if(temp->opd2.optype==OPreg && temp->opd2.regid==one && temp->opd2.version==two)temp->opd2=opd;
            }
            else if(temp->irop==IRarg){
                if(temp->opd1.optype==OPreg && temp->opd1.regid==one && temp->opd1.version==two)temp->opd1=opd;
            }
        }
    }
}

void replace_constant(CFG *cfg){
    Lattice temp;
    for(int blockid=0;blockid<cfg->blocknum;blockid++){
        for(int i=0;i<cfg->bblock[blockid].phiset.phinum;i++){
            phi *curphi=&(cfg->bblock[blockid].phiset.phicode[i]);
            temp=return_lattice(curphi->phiid);
            if(temp.vartype==laconst){
                traversal_constant(curphi->phiid,temp.constvar,cfg);
                free(curphi->argset);
                curphi->argset=NULL;
                for(int j=i;j<cfg->bblock[blockid].phiset.phinum-1;j++)
                    cfg->bblock[blockid].phiset.phicode[j]=cfg->bblock[blockid].phiset.phicode[j+1];
                cfg->bblock[blockid].phiset.phinum--;
                i--;
            }
        }
        for(int i=cfg->bblock[blockid].startcode;i<=cfg->bblock[blockid].endcode;i++){
            Tac *curtac=&(tacset.taccode[i]);//分析只涉及到运算和mov，主要是mov的移动
            switch(curtac->irop){
                case IRmov:
                case IRadd: case IRmul: case IRsub: case IRdiv: case IRmod:
                case IRequal: case IRnequal: case IRless: case IRmore:
                case IRlequal: case IRmequal:break;
                default:continue;
            }
            if(curtac->rst.optype==OPreg){
                temp=return_lattice(curtac->rst);
                if(temp.vartype==laconst){
                    traversal_constant(curtac->rst,temp.constvar,cfg);
                    curtac->irop==IRnull;
                }
            }
        }
    }
}

void SCCP(){
    for(int i=0;i<roughbb.funcnum;i++){
        CFG *curcfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
        int vregsize=roughbb.funcsymbolset[i]->infor.func.vregnum;
        int localidx=roughbb.funcsymbolset[i]->infor.func.localnum;

        ifuseinited=(bool*)calloc(curcfg->blocknum,sizeof(bool));

        useset=(Useset**)malloc(sizeof(Useset*)*(vregsize+localidx));
        for(int j=0;j<vregsize+localidx;j++){
            useset[j]=(Useset*)malloc(sizeof(Useset)*all_version_statistics[i][j]);
            for(int k=0;k<all_version_statistics[i][j];k++){
                useset[j][k].volume=20;
                useset[j][k].size=0;
                useset[j][k].useinfo=(Useinfo*)malloc(sizeof(Useinfo)*volume);
            }
        }

        lattice=(Lattice**)malloc(sizeof(Lattice*)*(vregsize+localidx));
        real_fromblock=(int**)malloc(sizeof(int*)*(vregsize+localidx));
        for(int j=0;j<vregsize+localidx;j++){
            real_fromblock[j]=(int*)malloc(sizeof(int)*all_version_statistics[i][j]);
            lattice[j]=(Lattice*)malloc(sizeof(Lattice)*all_version_statistics[i][j]);
            for(int k=0;k<all_version_statistics[i][j];k++){
                lattice[j][k].vartype=latop;
                real_fromblock[j][k]=-1;
            }
        }//第一坐标是vreg和localid的编号，第二坐标是version

        volume=100;
        worklist=(Worklist*)malloc(sizeof(Worklist)*volume);
        head=0;last=0;

        reachblock=(bool*)malloc(sizeof(bool)*(curcfg->blocknum));
        for(int j=0;j<curcfg->blocknum;j++)reachblock[j]=false;
        reachblock[0]=true;

        ifblockin=(bool*)calloc(curcfg->blocknum,sizeof(bool));
        iftacin=(bool*)calloc(tacset.codenum,sizeof(bool));
        pushblock(0,curcfg);

        // for(int blockid=0;blockid<curcfg->blocknum;blockid++){
        //     for(int j=0;j<curcfg->bblock[blockid].phiset.phinum;j++){
        //         phi *curphi=&(curcfg->bblock[blockid].phiset.phicode[j]);
        //         for(int k=0;k<curcfg->bblock[blockid].frontnum;k++){
        //             if(curphi->argset[k].optype==OPreg)addinblock(blockid,curphi->argset[k].regid,curphi->argset[k].version);
        //         }
        //     }
        //     for(int j=curcfg->bblock[blockid].startcode;j<=curcfg->bblock[blockid].endcode;j++){//已经是全局分析阶段了，直接遍历所有
        //         Tac *curtac=&(tacset.taccode[j]);//加入use集合，与把常量push进worklist
        //         if(curtac->irop==IRmov){
        //             if(curtac->opd1.optype==OPconstfloat || curtac->opd1.optype==OPconstint)pushtac(j);//常量推入
        //             else if(curtac->opd1.optype==OPreg)addintac(j,curtac->opd1.regid,curtac->opd1.version);//使用
        //         }
        //         else if(curtac->irop==IRadd || curtac->irop==IRmul || curtac->irop==IRmod || curtac->irop==IRdiv || curtac->irop==IRsub){
        //                    if((curtac->opd1.optype==OPconstfloat && curtac->opd2.optype==OPconstfloat) || 
        //                       (curtac->opd1.optype==OPconstfloat && curtac->opd2.optype==OPconstint) || 
        //                       (curtac->opd1.optype==OPconstint && curtac->opd2.optype==OPconstint) ||
        //                       (curtac->opd1.optype==OPconstint && curtac->opd2.optype==OPconstfloat)) {
        //                         pushtac(j);
        //                     }
        //                     if(curtac->opd1.optype==OPreg)addintac(j,curtac->opd1.regid,curtac->opd1.version);
        //                     if(curtac->opd2.optype==OPreg)addintac(j,curtac->opd2.regid,curtac->opd2.version);
        //         }
        //         else if(curtac->irop==IRbr){
        //             if(curtac->rst.optype==OPconstfloat || curtac->rst.optype==OPconstint)pushtac(j);
        //             if(curtac->rst.optype==OPreg){
        //                 addintac(j,curtac->rst.regid,curtac->rst.version);
        //                 addinblock(blockid,curtac->rst.regid,curtac->rst.version);//这个寄存器改变时需要重新评估状况
        //             }
        //         }
        //         else if(curtac->irop==IRequal || curtac->irop==IRmequal || curtac->irop==IRlequal || 
        //             curtac->irop==IRnequal || curtac->irop==IRless || curtac->irop==IRmore){
        //             if(curtac->opd1.optype==OPreg)addintac(j,curtac->opd1.regid,curtac->opd1.version);
        //             if(curtac->opd2.optype==OPreg)addintac(j,curtac->opd2.regid,curtac->opd2.version);
        //         }
        //         else if(curtac->irop==IRads){
        //             if(curtac->opd1.optype==OPreg)addintac(j,curtac->opd1.regid,curtac->opd1.version);
        //             if(curtac->opd2.optype==OPreg)addintac(j,curtac->opd2.regid,curtac->opd2.version);
        //         }
        //         else if(curtac->irop==IRarg || curtac->irop==IRreturn){
        //             if(curtac->opd1.optype==OPreg)addintac(j,curtac->opd1.regid,curtac->opd1.version);
        //         }
        //     }
        // }

        while(head<last){
            Worklist curworklist=worklist[head++];
            // if(curworklist.worktype==woblock){
            //     printf("block:%d\n",curworklist.workid);
            // }
            // else{
            //     printf("tacid:%d\n",curworklist.workid);
            // }
            if(curworklist.worktype==woblock){
                ifblockin[curworklist.workid]=false;
                block_condition(curworklist.workid,curcfg);
            }
            else{
                iftacin[curworklist.workid]=false;
                tac_condition(curworklist.workid,curcfg);
            }
        }

        free(ifblockin);
        free(iftacin);

        // for(int j=0;j<vregsize+localidx;j++){
        //     for(int k=0;k<all_version_statistics[i][j];k++){
        //         if(lattice[j][k].vartype==latop)printf("reg%d.%d:latop\n",j,k);
        //         else if(lattice[j][k].vartype==laconst)printf("reg%d.%d:const\n",j,k);
        //         else printf("reg%d,%d:unknown\n",j,k);
        //     }
        // }
        // if(i==0){
        //     for(int j=0;j<useset[8][1].size;j++){
        //         if(useset[8][1].useinfo[j].type==uetac)printf("tacid:%d\n",useset[8][1].useinfo[j].useid);
        //         else printf("blockid:%d\n",useset[8][1].useinfo[j].useid);
        //     }
        // }
        replace_constant(curcfg);

        for (int blockid=0;blockid<curcfg->blocknum;blockid++){
            for (int j=curcfg->bblock[blockid].startcode;j<=curcfg->bblock[blockid].endcode;j++){
                Tac *temp=&(tacset.taccode[j]);
                if(temp->irop!=IRbr)continue;
                if(temp->rst.optype!=OPconstint && temp->rst.optype!=OPconstfloat)continue;
                int tempflag;
                if (temp->rst.optype==OPconstint)tempflag=(temp->rst.data.constint!=0);
                else tempflag=(temp->rst.data.constfloat!=0.0f);

                temp->irop=IRgoto;
                if(tempflag){
                    temp->opd2.optype=OPnull;
                    temp->rst.optype=OPnull;
                }
                else{
                    temp->opd1.data.labelads=temp->opd2.data.labelads;
                    temp->opd2.optype=OPnull;
                    temp->rst.optype=OPnull;
                }
            }
        }

        for(int j=0;j<vregsize+localidx;j++){
            for(int k=0;k<all_version_statistics[i][j];k++){
                free(useset[j][k].useinfo);
            }
            free(real_fromblock[j]);
            free(lattice[j]);
            free(useset[j]);
        }
        free(real_fromblock);
        free(lattice);
        free(useset);
        free(worklist);
        free(reachblock);
        free(ifuseinited);
    }
}