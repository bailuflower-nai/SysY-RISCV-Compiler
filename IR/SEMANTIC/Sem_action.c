#include "Basic_datastructure.h"

extern Symbolstack symbolstack;
extern Symbolset symbolset;

void Initstack(Symbolstack *symbolstack){
    symbolstack->stacksize=100;
    symbolstack->stacks=(int*)malloc(sizeof(int)*(symbolstack->stacksize));
    symbolstack->top=0;
}

void largerstack(Symbolstack *symbolstack){
    symbolstack->stacksize*=2;
    symbolstack->stacks=realloc(symbolstack->stacks,sizeof(int)*(symbolstack->stacksize));
}//23333这个函数应该用不到了

int search(Symbolstack *symbolstack,char *var){//传地址即可
    int pos=symbolstack->top-1;
    int *temp=symbolstack->stacks;
    // printf("search(%s), stack top=%d:\n", var, symbolstack->top);
    while(pos>=0){
        int ads=temp[pos];
        // printf("  pos %d: ads=%d, symname='%s', type=%d, ifvar=%d\n",
        //        pos, ads,symbolset.sets[ads].symname, symbolset.sets[ads].type.base, symbolset.sets[ads].type.ifvar);
        if(!strcmp(symbolset.sets[ads].symname,var))return ads;
        else pos--;
    }
    // fprintf(stderr,"Semantic error: cannot find symbol '%s' in current scope.\n",var);
    // fprintf(stderr,"Current stack top = %d\n",symbolstack->top);
    // for (int i = 0; i < symbolstack->top; ++i) {
    //     int a = symbolstack->stacks[i];
    //     fprintf(stderr, "  stack[%d] = %d (%s)\n", i, a,
    //             (a>=0 && a<symbolset.symbolsize && symbolset.sets[a].symname) ? symbolset.sets[a].symname : "???");
    // }
    // for (int i = 0; i < symbolset.symbolsize; i++) {
//     if (symbolset.ifused[i]) {
//         printf("symbolset[%d]: %s\n", i, symbolset.sets[i].symname);
//     }
// }
//     exit(1);
    return -1;
}

void push(Symbolstack *symbolstack,int ads){
    if(symbolstack->top>=symbolstack->stacksize)largerstack(symbolstack);
    symbolstack->stacks[(symbolstack->top)++]=ads;
        // printf("name:%s type:%s\n",symbolset.sets[ads].symname,symbolset.sets[ads].type.base==Sint?"int":(symbolset.sets[ads].type.base==Sfloat?"float":"void"));
}

void pop(Symbolstack *symbolstack,int startpos){
    symbolstack->top=startpos;
}

void Initsymbolset(){
    symbolset.symbolsize=100;
    symbolset.sets=(Symbol*)malloc(sizeof(Symbol)*(symbolset.symbolsize));
    symbolset.varsize=0;
    symbolset.ifused=(int*)calloc(symbolset.symbolsize,sizeof(int));
}

void largersymbolset(){
    int tempsize=symbolset.symbolsize;
    symbolset.symbolsize*=2;
    symbolset.sets=realloc(symbolset.sets,sizeof(Symbol)*(symbolset.symbolsize));
    int *temp=(int*)calloc(symbolset.symbolsize,sizeof(int));
    memcpy(temp,symbolset.ifused,tempsize*sizeof(int));
    free(symbolset.ifused);
    symbolset.ifused=temp;
}

int hashads(char *temp){//djb2,二次冲突，在这个函数中一次性找到存放地址//这个函数应该只是在分配symbolset的时候才会用
    if(symbolset.varsize>=symbolset.symbolsize)largersymbolset();

    unsigned long djb2=5381;
    char c;
    while((c=*temp++)){
        djb2=((djb2 << 5)+djb2)+c;
    }
    int tempads=djb2 & (symbolset.symbolsize-1);
    while(symbolset.ifused[tempads]){
        tempads=(tempads+1)%symbolset.symbolsize;
    }
    symbolset.ifused[tempads]=1;
    symbolset.varsize++;
    return tempads;//真实地址
}

int calculate_int(ASTNode *head,Symbolstack *symbolstack){//用于计算一些已经明确是常量的表达式,且确定是整数
    if(head->nodetype==Intlit)return head->nodedata.intlit.constint;
    if(head->nodetype==Floatlit)return (int)(head->nodedata.floatlit.constfloat);
    if(head->nodetype==Lval){//这个表示const定义的常量
        int ads=search(symbolstack,head->nodedata.lval.lvalname);
        if(ads!=-1)if(symbolset.sets[ads].type.base==Sint && symbolset.sets[ads].type.ifconst)return symbolset.sets[ads].infor.var.constint;
        
    }
    if(head->nodetype==Addexp){
        if(!strcmp(head->nodedata.addexp.op,"+"))return calculate_int(head->nodedata.addexp.lexp,symbolstack)+calculate_int(head->nodedata.addexp.rexp,symbolstack);
        else return calculate_int(head->nodedata.addexp.lexp,symbolstack)-calculate_int(head->nodedata.addexp.rexp,symbolstack);
    }
    if(head->nodetype==Multexp){
        if(!strcmp(head->nodedata.multexp.op,"*"))return calculate_int(head->nodedata.multexp.lexp,symbolstack)*calculate_int(head->nodedata.multexp.rexp,symbolstack);
        else if(!strcmp(head->nodedata.multexp.op,"/"))return calculate_int(head->nodedata.multexp.lexp,symbolstack)/calculate_int(head->nodedata.multexp.rexp,symbolstack);
        else return (int)calculate_int(head->nodedata.multexp.lexp,symbolstack)%(int)calculate_int(head->nodedata.multexp.rexp,symbolstack);
    }//先写基本功能，奇怪的表达式不考虑
    if(head->nodetype==Unaryexp){
        if(!strcmp(head->nodedata.unaryexp.op,"-"))return -calculate_int(head->child,symbolstack);
        else if(!strcmp(head->nodedata.unaryexp.op,"+"))return calculate_int(head->child,symbolstack);
        else if(!strcmp(head->nodedata.unaryexp.op,"!")){
            return !calculate_int(head->child,symbolstack);
        }
    }
    return 1;
}

float calculate_float(ASTNode *head,Symbolstack *symbolstack){//用于计算一些已经明确是常量的表达式,且确定是浮点数
    if(head->nodetype==Intlit)return head->nodedata.intlit.constint;
    if(head->nodetype==Floatlit)return head->nodedata.floatlit.constfloat;
    if(head->nodetype==Lval){//这个表示const定义的常量
        if(head->nodedata.lval.dim){//这是后续tac-cfg中数组初始化的扩展功能
            int numads=1;
            ASTNode *next=head->nodedata.lval.dim;
            while(next){
                numads*=calculate_int(next->child,NULL);
            }
            Symbol *sl=&(symbolset.sets[head->nodedata.lval.definition]);
            if(sl->type.base==Sint)return sl->infor.var.intarray[numads-1];
            else return sl->infor.var.floatarray[numads-1];
        }
        else{
            int ads=search(symbolstack,head->nodedata.lval.lvalname);
            if(ads!=-1){
                if(symbolset.sets[ads].type.base==Sint && symbolset.sets[ads].type.ifconst)return symbolset.sets[ads].infor.var.constint;
                else if(symbolset.sets[ads].type.base==Sfloat && symbolset.sets[ads].type.ifconst) return symbolset.sets[ads].infor.var.constfloat;
            }
        }
    }
    if(head->nodetype==Addexp){
        if(!strcmp(head->nodedata.addexp.op,"+"))return calculate_float(head->nodedata.addexp.lexp,symbolstack)+calculate_float(head->nodedata.addexp.rexp,symbolstack);
        else return calculate_float(head->nodedata.addexp.lexp,symbolstack)-calculate_float(head->nodedata.addexp.rexp,symbolstack);
    }
    if(head->nodetype==Multexp){
        if(!strcmp(head->nodedata.multexp.op,"*"))return calculate_float(head->nodedata.multexp.lexp,symbolstack)*calculate_float(head->nodedata.multexp.rexp,symbolstack);
        else if(!strcmp(head->nodedata.multexp.op,"/"))return calculate_float(head->nodedata.multexp.lexp,symbolstack)/calculate_float(head->nodedata.multexp.rexp,symbolstack);
        //浮点数不存在%，但是还是要操作的
        else return (int)calculate_int(head->nodedata.multexp.lexp,symbolstack)%(int)calculate_int(head->nodedata.multexp.rexp,symbolstack);
    }//先写基本功能，奇怪的表达式不考虑
    if(head->nodetype==Unaryexp){
        if(!strcmp(head->nodedata.unaryexp.op,"-"))return -calculate_float(head->child,symbolstack);
        else if(!strcmp(head->nodedata.unaryexp.op,"+"))return calculate_float(head->child,symbolstack);
        else if(!strcmp(head->nodedata.unaryexp.op,"!")){
            return !calculate_float(head->child,symbolstack);
        }
    }
    return 1;
}

void systemins(Symbolstack *symbolstack){//运行时
    int ads;
    //int getint
    ads=hashads("getint");
    push(symbolstack,ads);
    symbolset.sets[ads].type.base=Sint;
    symbolset.sets[ads].type.ifvar=false;
    symbolset.sets[ads].type.nfparam=0;
    symbolset.sets[ads].symname="getint";
    symbolset.sets[ads].infor.func.funclabel=-1;
    
    //int getch
    ads=hashads("getch");
    push(symbolstack,ads);
    symbolset.sets[ads].type.base=Sint;
    symbolset.sets[ads].type.ifvar=false;
    symbolset.sets[ads].type.nfparam=0;
    symbolset.sets[ads].symname="getch";
    symbolset.sets[ads].infor.func.funclabel=-2;

    //float getfloat
    ads=hashads("getfloat");
    push(symbolstack,ads);
    symbolset.sets[ads].type.base=Sfloat;
    symbolset.sets[ads].type.ifvar=false;
    symbolset.sets[ads].type.nfparam=0;
    symbolset.sets[ads].symname="getfloat";
    symbolset.sets[ads].infor.func.funclabel=-3;

    //int getarray(int[])
    ads=hashads("getarray");
    push(symbolstack,ads);
    symbolset.sets[ads].type.base=Sint;
    symbolset.sets[ads].type.ifvar=false;
    symbolset.sets[ads].type.nfparam=1;
    symbolset.sets[ads].symname="getarray";
    symbolset.sets[ads].infor.func.funclabel=-4;

    //int getfarray(float[])
    ads=hashads("getfarray");
    push(symbolstack,ads);
    symbolset.sets[ads].type.base=Sint;
    symbolset.sets[ads].type.ifvar=false;
    symbolset.sets[ads].type.nfparam=1;
    symbolset.sets[ads].symname="getfarray";
    symbolset.sets[ads].infor.func.funclabel=-5;

    //void putint(int)
    ads=hashads("putint");
    push(symbolstack,ads);
    symbolset.sets[ads].type.base=Svoid;
    symbolset.sets[ads].type.ifvar=false;
    symbolset.sets[ads].type.nfparam=1;
    symbolset.sets[ads].symname="putint";
    symbolset.sets[ads].infor.func.funclabel=-6;

    //void putch(int)
    ads=hashads("putch");
    push(symbolstack,ads);
    symbolset.sets[ads].type.base=Svoid;
    symbolset.sets[ads].type.ifvar=false;
    symbolset.sets[ads].type.nfparam=1;
    symbolset.sets[ads].symname="putch";
    symbolset.sets[ads].infor.func.funclabel=-7;

    //void putfloat(float)
    ads=hashads("putfloat");
    push(symbolstack,ads);
    symbolset.sets[ads].type.base=Svoid;
    symbolset.sets[ads].type.ifvar=false;
    symbolset.sets[ads].type.nfparam=1;
    symbolset.sets[ads].symname="putfloat";
    symbolset.sets[ads].infor.func.funclabel=-8;

    //void putarray(int,int[])
    ads=hashads("putarray");
    push(symbolstack,ads);
    symbolset.sets[ads].type.base=Svoid;
    symbolset.sets[ads].type.ifvar=false;
    symbolset.sets[ads].type.nfparam=2;
    symbolset.sets[ads].symname="putarray";
    symbolset.sets[ads].infor.func.funclabel=-9;

    //void putfarray(int,float[])
    ads=hashads("putfarray");
    push(symbolstack,ads);
    symbolset.sets[ads].type.base=Svoid;
    symbolset.sets[ads].type.ifvar=false;
    symbolset.sets[ads].type.nfparam=2;
    symbolset.sets[ads].symname="putfarray";
    symbolset.sets[ads].infor.func.funclabel=-10;

    //void starttime
    ads=hashads("starttime");
    push(symbolstack,ads);
    symbolset.sets[ads].type.base=Svoid;
    symbolset.sets[ads].type.ifvar=false;
    symbolset.sets[ads].type.nfparam=0;
    symbolset.sets[ads].symname="starttime";
    symbolset.sets[ads].infor.func.funclabel=-11;

    //void stoptime
    ads=hashads("stoptime");
    push(symbolstack,ads);
    symbolset.sets[ads].type.base=Svoid;
    symbolset.sets[ads].type.ifvar=false;
    symbolset.sets[ads].type.nfparam=0;
    symbolset.sets[ads].symname="stoptime";
    symbolset.sets[ads].infor.func.funclabel=-12;

}
