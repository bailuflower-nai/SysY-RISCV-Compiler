#include "Basic_datastructure.h"

extern Label label;
extern int vregidx;
extern Symbolset symbolset;

void Inittac(){
    tacset.tacsize=200;
    tacset.codenum=0;
    tacset.taccode=(Tac*)malloc(sizeof(Tac)*(tacset.tacsize));
}

void largertac(){
    tacset.tacsize*=2;
    tacset.taccode=realloc(tacset.taccode,sizeof(Tac)*(tacset.tacsize));
}

void Initlabel(){
    label.labelsize=100;
    label.labelset=(int*)malloc(sizeof(int)*(label.labelsize));
    label.labelidx=0;
}

void largerlabel(){
    label.labelsize*=2;
    label.labelset=realloc(label.labelset,sizeof(int)*(label.labelsize));
}

int new_label(){
    if(label.labelidx>=label.labelsize)largerlabel();
    return label.labelidx++;
}

IRoperand new_vreg(){
    IRoperand temp;
    temp.optype=OPreg;
    temp.regid=vregidx++;
    temp.regtype=regvoid;
    return temp;
}

IRoperand labelopd(int labelidx){
    IRoperand tempopd;
    tempopd.optype=OPlabel;
    tempopd.data.labelads=labelidx;
    return tempopd;
}

IRoperand emptyopd(){
    IRoperand temp;
    temp.optype=OPnull;
    return temp;
}

IRoperand varopd(int declads){
    IRoperand tempopd;
    if(symbolset.sets[declads].type.ifconst && symbolset.sets[declads].type.base==Sint && symbolset.sets[declads].type.ndim==0){
        tempopd.optype=OPconstint;
        tempopd.data.constint=symbolset.sets[declads].infor.var.constint;
    }
    else if(symbolset.sets[declads].type.ifconst && symbolset.sets[declads].type.base==Sfloat && symbolset.sets[declads].type.ndim==0){
        tempopd.optype=OPconstfloat;
        tempopd.data.constfloat=symbolset.sets[declads].infor.var.constfloat;
    }
    else{
        tempopd.optype=OPvar;
        tempopd.data.symbolads=declads;
    }

    return tempopd;
}

IRoperand constint(int index){
    IRoperand tempopd;
    tempopd.optype=OPconstint;
    tempopd.data.constint=index;
    return tempopd;
}

IRoperand constfloat(float index){
    IRoperand tempopd;
    tempopd.optype=OPconstfloat;
    tempopd.data.constfloat=index;
    return tempopd;
}

float tac_calculate_int(ASTNode *head){
    if(head->nodetype==Intlit)return head->nodedata.intlit.constint;
    if(head->nodetype==Floatlit)return head->nodedata.floatlit.constfloat;
    if(head->nodetype==Lval){
        if(head->nodedata.lval.dim){//这是后续tac-cfg中数组初始化的扩展功能
            int numads=1;
            ASTNode *next=head->nodedata.lval.dim;
            while(next){
                numads*=tac_calculate_int(next->child);
            }
            return symbolset.sets[head->nodedata.lval.definition].infor.var.intarray[numads-1];
        }
        else{
            int numads=head->nodedata.lval.definition;
            return symbolset.sets[numads].infor.var.constint;//
        }
    }
    if(head->nodetype==Addexp){
        if(!strcmp(head->nodedata.addexp.op,"+"))return tac_calculate_int(head->nodedata.addexp.lexp)+tac_calculate_int(head->nodedata.addexp.rexp);
        else return tac_calculate_int(head->nodedata.addexp.lexp)-tac_calculate_int(head->nodedata.addexp.rexp);
    }
    if(head->nodetype==Multexp){
        if(!strcmp(head->nodedata.multexp.op,"*"))return tac_calculate_int(head->nodedata.multexp.lexp)*tac_calculate_int(head->nodedata.multexp.rexp);
        else if(!strcmp(head->nodedata.multexp.op,"/"))return tac_calculate_int(head->nodedata.multexp.lexp)/tac_calculate_int(head->nodedata.multexp.rexp);
        else return (int)tac_calculate_int(head->nodedata.multexp.lexp)%(int)tac_calculate_int(head->nodedata.multexp.rexp);
    }
    if(head->nodetype==Unaryexp){
        if(!strcmp(head->nodedata.unaryexp.op,"-"))return -tac_calculate_int(head->child);
        else if(!strcmp(head->nodedata.unaryexp.op,"+"))return tac_calculate_int(head->child);
        else if(!strcmp(head->nodedata.unaryexp.op,"!"))return !tac_calculate_int(head->child);
    }

    return 0;
}

float tac_calculate_float(ASTNode *head){//用于计算全局数组初始化时用到的常量值
    if(head->nodetype==Intlit)return head->nodedata.intlit.constint;
    if(head->nodetype==Floatlit)return head->nodedata.floatlit.constfloat;
    if(head->nodetype==Lval){//这个表示const定义的常量
        if(head->nodedata.lval.dim){//这是后续tac-cfg中数组初始化的扩展功能
            int numads=1;
            ASTNode *next=head->nodedata.lval.dim;
            while(next){
                numads*=tac_calculate_int(next->child);
            }
            Symbol *sl=&(symbolset.sets[head->nodedata.lval.definition]);
            if(sl->type.base==Sint)return sl->infor.var.intarray[numads-1];
            else return sl->infor.var.floatarray[numads-1];
        }
        else{
            int ads=head->nodedata.lval.definition;
            if(symbolset.sets[ads].type.base==Sint)return symbolset.sets[ads].infor.var.constint;
            else if(symbolset.sets[ads].type.base==Sfloat) return symbolset.sets[ads].infor.var.constfloat;
        }
    }
    if(head->nodetype==Addexp){
        if(!strcmp(head->nodedata.addexp.op,"+"))return tac_calculate_float(head->nodedata.addexp.lexp)+tac_calculate_float(head->nodedata.addexp.rexp);
        else return tac_calculate_float(head->nodedata.addexp.lexp)-tac_calculate_float(head->nodedata.addexp.rexp);
    }
    if(head->nodetype==Multexp){
        if(!strcmp(head->nodedata.multexp.op,"*"))return tac_calculate_float(head->nodedata.multexp.lexp)*tac_calculate_float(head->nodedata.multexp.rexp);
        else if(!strcmp(head->nodedata.multexp.op,"/"))return tac_calculate_float(head->nodedata.multexp.lexp)/tac_calculate_float(head->nodedata.multexp.rexp);
        //浮点数不存在%，但是还是要操作的
        else return (int)tac_calculate_int(head->nodedata.multexp.lexp)%(int)tac_calculate_int(head->nodedata.multexp.rexp);
    }
    if(head->nodetype==Unaryexp){
        if(!strcmp(head->nodedata.unaryexp.op,"-"))return -tac_calculate_float(head->child);
        else if(!strcmp(head->nodedata.unaryexp.op,"+"))return tac_calculate_float(head->child);
        else if(!strcmp(head->nodedata.unaryexp.op,"!"))return !tac_calculate_float(head->child);
    }

    return 0;
}

void init0(Symbol *tempsymbol,int depth,int ndim,int *index){
    int cur_size=tempsymbol->type.dim[depth];
    for(int i=0;i<cur_size;i++){
        if(depth<ndim-1){
            init0(tempsymbol,depth+1,ndim,index);
        }
        else (*index)++;
    }
}

ASTNode* Initfunction_int(Symbol *tempsymbol,ASTNode *tempinit,int depth,int *index){
    int cur_size=tempsymbol->type.dim[depth];//记录当前所在维度的大小
    ASTNode *temp=(tempinit && tempinit->nodetype==Initlist)?tempinit->child:tempinit;
    
    for(int i=0;i<cur_size;i++){
        if(temp && temp->nodetype==Initlist){//嵌套
            temp=Initfunction_int(tempsymbol,temp,depth+1,index);
        }
        else if(temp){//表达式
            if(depth==tempsymbol->type.ndim-1){
                tempsymbol->infor.var.intarray[(*index)++]=tac_calculate_int(temp);
                temp=temp->bro;
            }
            else temp=Initfunction_int(tempsymbol,temp,depth+1,index);
        }
        else{
            if(depth<tempsymbol->type.ndim-1){
                init0(tempsymbol,depth+1,tempsymbol->type.ndim,index);
                break;
            }
            else (*index)++;//直接加
        }
    }

    if(tempinit && tempinit->nodetype==Initlist)return tempinit->bro;
    else return temp;
}

ASTNode* Initfunction_float(Symbol *tempsymbol,ASTNode *tempinit,int depth,int *index){
    int cur_size=tempsymbol->type.dim[depth];//记录当前所在维度的大小
    ASTNode *temp=(tempinit && tempinit->nodetype==Initlist)?tempinit->child:tempinit;
    
    for(int i=0;i<cur_size;i++){
        if(temp && temp->nodetype==Initlist){//嵌套
            temp=Initfunction_float(tempsymbol,temp,depth+1,index);
        }
        else if(temp){//表达式
            if(depth==tempsymbol->type.ndim-1){
                tempsymbol->infor.var.floatarray[(*index)++]=tac_calculate_float(temp);
                temp=temp->bro;
            }
            else temp=Initfunction_float(tempsymbol,temp,depth+1,index);
        }
        else{
            if(depth<tempsymbol->type.ndim-1){
                init0(tempsymbol,depth+1,tempsymbol->type.ndim,index);
                break;
            }
            else (*index)++;//直接加
        }
    }

    if(tempinit && tempinit->nodetype==Initlist)return tempinit->bro;
    else return temp;
}

void emit(IRop tempirop,IRoperand tempopd1,IRoperand tempopd2,IRoperand temprst){
    if(tacset.codenum>=tacset.tacsize)largertac();
    if(tempirop==IRlabel){
        int idx=tempopd1.data.labelads;
        label.labelset[idx]=tacset.codenum;//注意，我的labelset指向的是当前label位置
    }
    tacset.taccode[tacset.codenum].irop=tempirop;
    tacset.taccode[tacset.codenum].opd1=tempopd1;
    tacset.taccode[tacset.codenum].opd2=tempopd2;
    tacset.taccode[tacset.codenum].rst=temprst;
    tacset.codenum++;
}

int bytesize(Symbol tempsymbol){
    switch(tempsymbol.type.base){
        case Sint:return 4;break;
        case Sfloat:return 4;break;
        default:return 0;break;
    }
}

bool issys(char *temp){
    if(!strcmp(temp,"getint") || !strcmp(temp,"getch") || !strcmp(temp,"getfloat") ||
    !strcmp(temp,"getarray") || !strcmp(temp,"getfarray") || !strcmp(temp,"putint") ||
    !strcmp(temp,"putch") || !strcmp(temp,"putfloat") || !strcmp(temp,"putarray") ||
    !strcmp(temp,"putfarray") || !strcmp(temp,"starttime") || !strcmp(temp,"stoptime") || !strcmp(temp,"memset"))return true;
    else return false;
}
