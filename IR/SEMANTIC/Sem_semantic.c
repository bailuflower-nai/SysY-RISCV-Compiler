#define _POSIX_C_SOURCE 200809L//strdup
#include "Sem_action.h"

Symbolset symbolset;//全局变量，不做指针，方便转移
// void typecheck(ASTNode *head,Symbol){

// }
//这个遍历函数是个选择性的函数，所以无关语句会自动跳过，因为我在stmt等控制了流动
void Semantic_traversal(ASTNode *head,Symbolstack *symbolstack){//遍历阶段就把符号表添加和ident链接，还有类型检查做了
    if(head->nodetype==Compunit){//                                  对于赋值表达式，可以检查左右类型是否不一致
        ASTNode *temp=head->child;
        while(temp){
            Semantic_traversal(temp,symbolstack);
            temp=temp->bro;
        }
    }//compunit不控制出栈

    if(head->nodetype==Block){
        int startpos=symbolstack->top;
        ASTNode *temp=head->child;
        while(temp){
            Semantic_traversal(temp,symbolstack);
            temp=temp->bro;
        }
        pop(symbolstack,startpos);
    }//block控制栈,本质上if，while也是block

    if(head->nodetype==Stmt){//语句
        ASTNode *temp=head->child;
        while(temp){
            Semantic_traversal(temp,symbolstack);
            temp=temp->bro;
        }
    }//语句显然是检查阶段，最终要聚到lval，其他的跳过

    if(head->nodetype==Lval){//链接阶段,同时要设置它的semtype
        char *tempname=head->nodedata.lval.lvalname;
        int ads=search(symbolstack,tempname);
        head->semtype.base=symbolset.sets[ads].type.base;//这是为了表达式确定类型
        head->nodedata.lval.definition=ads;//这是将ident和符号表链接，直接接在树中,注意，funcall也要这样做
        ASTNode *temp=head->nodedata.lval.dim;
        while(temp){
            Semantic_traversal(temp,symbolstack);
            temp=temp->bro;
        }
    }//实际上，funcall的链接操作也是在这里做的，详见funcall



    if(head->nodetype==Declstmt){//decl应该在这里进行添加，因为declstmt包含了const和type信息
        ASTNode *temp=head->child;

        while(temp){
            char *name=temp->nodedata.decl.varname;
            int ads=hashads(name);//有关占用标记，变量计数的操作在寻找地址时就做了
            symbolset.sets[ads].symname=strdup(name);
            symbolset.sets[ads].type.ifvar=true;
            symbolset.sets[ads].type.dim=NULL;
            symbolset.sets[ads].infor.var.isparam=false;
            symbolset.sets[ads].infor.var.constint=0;
            symbolset.sets[ads].infor.var.constfloat=0;
            symbolset.sets[ads].infor.var.inited=false;

            symbolset.sets[ads].infor.var.offset=-1;//默认偏移量
            symbolset.sets[ads].vn=0;
            if(!strcmp(head->nodedata.declstmt.vartype,"int"))symbolset.sets[ads].type.base=Sint;
            else symbolset.sets[ads].type.base=Sfloat;
            symbolset.sets[ads].type.ndim=0;
            symbolset.sets[ads].type.ifconst=head->nodedata.declstmt.ifconst;
            if(temp->nodedata.decl.init)Semantic_traversal(temp->nodedata.decl.init,symbolstack);
            if(temp->nodedata.decl.init && !temp->nodedata.decl.dim){
                symbolset.sets[ads].infor.var.inited=true;
                ASTNode *numindex=temp->nodedata.decl.init->child;//这里init挂的是initlist，它的child显然是表达式，对于const来说
                if(symbolset.sets[ads].type.base==Sfloat){
                    symbolset.sets[ads].infor.var.constfloat=calculate_float(numindex,symbolstack);
                }
                else symbolset.sets[ads].infor.var.constint=calculate_int(numindex,symbolstack);
            }//基本量设置
            //对于数组变量的dim，一些示例使用到了const，那么就需要直接计算出来存储到dim里
            ASTNode *tempsub=temp->nodedata.decl.dim;//注意挂的是arraysub，arraysub的child才是表达式
            if(tempsub==NULL)symbolset.sets[ads].type.dim=NULL;//
            else{
                int ndims=0;
                ASTNode *dimtemp=tempsub;
                while(dimtemp){ndims++;dimtemp=dimtemp->bro;}
                symbolset.sets[ads].type.dim=calloc(ndims,sizeof(int));
                symbolset.sets[ads].type.ndim=ndims;
                int index=0;
                while(tempsub){
                    if(tempsub->child){
                    Semantic_traversal(tempsub->child,symbolstack);
                    symbolset.sets[ads].type.dim[index++]=calculate_int(tempsub->child,symbolstack);//0表示未填入
                    }
                    else{index++;}//注意每次都要切换维度
                    tempsub=tempsub->bro;
                }
            }//这里创建完毕symbol，该入栈了
            
            push(symbolstack,ads);
            temp->nodedata.decl.symbolads=ads;//后面写tac有用
            temp=temp->bro;
        }
    }

    if(head->nodetype==Funcdef){//添加阶段     
        int ads=hashads(head->nodedata.funcdef.funcname);
        push(symbolstack,ads);
        int startpos=symbolstack->top;//首先需要压栈的就是函数本身的声明,emmm，或者说是进入symbolset
        symbolset.sets[ads].symname=strdup(head->nodedata.funcdef.funcname);
        symbolset.sets[ads].type.ifvar=false;
        symbolset.sets[ads].type.nfparam=0;
        symbolset.sets[ads].infor.func.funcfg=NULL;
        head->nodedata.funcdef.definition=ads;
        if(!strcmp(head->nodedata.funcdef.functype,"int"))symbolset.sets[ads].type.base=Sint;
        else if(!strcmp(head->nodedata.funcdef.functype,"float"))symbolset.sets[ads].type.base=Sfloat;
        else symbolset.sets[ads].type.base=Svoid;

        ASTNode *temp=head->nodedata.funcdef.fparam->child;
        int nfparams=0;
        while(temp){nfparams++;temp=temp->bro;}
        temp=head->nodedata.funcdef.fparam->child;//这里接的是一系列的declstmt
        symbolset.sets[ads].infor.func.fparamset=(int*)calloc(nfparams,sizeof(int));
        symbolset.sets[ads].type.nfparam=nfparams;
        int index=0;
        while(temp){
            Semantic_traversal(temp,symbolstack);//这是一个声明,传回来的时候，应该只压了一次栈
            symbolset.sets[ads].infor.func.fparamset[index++]=symbolstack->stacks[symbolstack->top-1];
            symbolset.sets[symbolstack->stacks[symbolstack->top-1]].infor.var.isparam=true;
            temp=temp->bro;
        }

        Semantic_traversal(head->child,symbolstack);//通过block结点进入循环

        pop(symbolstack,startpos);//函数体的symbol在compuint压栈
    }

    if(head->nodetype==Funcall){//检查阶段
        ASTNode *temp=head->nodedata.funcall.funcname;//这是个lval
        Semantic_traversal(temp,symbolstack);
        head->semtype.base=temp->semtype.base;
        temp=head->child;
        while(temp){
            Semantic_traversal(temp,symbolstack);//这是表达式类型检查,实际上，这些东西最终都会染上semtype标记
            temp=temp->bro;
        }
    }

    if(head->nodetype==Ifstmt){//添加阶段，检查阶段
        ASTNode *temp=head->nodedata.ifstmt.condexp;
        if(temp)Semantic_traversal(temp,symbolstack);//表达式修饰
        temp=head->nodedata.ifstmt.ifblock;
        if(temp)Semantic_traversal(temp,symbolstack);
        temp=head->nodedata.ifstmt.elseblock;
        if(temp)Semantic_traversal(temp,symbolstack);
    }

    if(head->nodetype==Whilestmt){//同上
        ASTNode *temp=head->nodedata.whilestmt.condexp;
        if(temp)Semantic_traversal(temp,symbolstack);//表达式修饰
        temp=head->nodedata.whilestmt.whileblock;
        if(temp)Semantic_traversal(temp,symbolstack);
    }

    if(head->nodetype==Assignexp){//检查左值,或许右值要进行类型检查？
        ASTNode *temp=head->nodedata.assignexp.lval;
        Semantic_traversal(temp,symbolstack);
        temp=head->nodedata.assignexp.rval;
        Semantic_traversal(temp,symbolstack);
        head->semtype.base=temp->semtype.base;//赋值表达式的类型设置为右值
    }

    if(head->nodetype==Unaryexp){//左值检查
        ASTNode *temp=head->child;
        Semantic_traversal(temp,symbolstack);//他最终会回归到lval

        head->semtype.base=temp->semtype.base;
    }

    if(head->nodetype==Addexp || head->nodetype==Multexp || head->nodetype==Eqexp || head->nodetype==Relexp ||
    head->nodetype==Lorexp || head->nodetype==Landexp){//左值检查，这应该是类型检查的一部分
        ASTNode *templeft=NULL,*tempright=NULL;
        switch(head->nodetype){
            case Addexp:
            templeft=head->nodedata.addexp.lexp;
            tempright=head->nodedata.addexp.rexp;
            break;
            case Multexp:
            templeft=head->nodedata.multexp.lexp;
            tempright=head->nodedata.multexp.rexp;
            break;
            case Eqexp:
            templeft=head->nodedata.eqexp.lexp;
            tempright=head->nodedata.eqexp.rexp;
            break;
            case Relexp:
            templeft=head->nodedata.relexp.lexp;
            tempright=head->nodedata.relexp.rexp;
            break;
            case Lorexp:
            templeft=head->nodedata.lorexp.lexp;
            tempright=head->nodedata.lorexp.rexp;
            break;
            case Landexp:
            templeft=head->nodedata.landexp.lexp;
            tempright=head->nodedata.landexp.rexp;
            break;
            default:break;
        }
        Semantic_traversal(templeft,symbolstack);
        Semantic_traversal(tempright,symbolstack);//后序设置
        if(head->nodetype==Eqexp || head->nodetype==Relexp || head->nodetype==Lorexp || head->nodetype==Landexp){
            head->semtype.base=Sint;
        }
        else if(templeft->semtype.base==Sint && tempright->semtype.base==Sint)head->semtype.base=Sint;
        else if(templeft->semtype.base==Sfloat || tempright->semtype.base==Sfloat)head->semtype.base=Sfloat;
        else head->semtype.base=Svoid;//一般不会得到
    }

    if(head->nodetype==Returnstmt){
        ASTNode *temp=head->child;
        if(temp)Semantic_traversal(temp,symbolstack);//标记表达式的semtype
    }

    if(head->nodetype==Initlist){
        ASTNode *temp=head->child;
        while(temp){
            if(temp)Semantic_traversal(temp,symbolstack);
            temp=temp->bro;
        }
    }

}
void Semantic(ASTNode *ASTfile){
    Initsymbolset();

    Symbolstack *symbolstack=(Symbolstack*)malloc(sizeof(Symbolstack));
    Initstack(symbolstack);
    systemins(symbolstack);
    Semantic_traversal(ASTfile,symbolstack);
    free(symbolstack->stacks);
    free(symbolstack);

}

