#ifndef Basic_datastructure
#define Basic_datastructure

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include <stddef.h>
#include <math.h>


typedef struct source{
    char *charfile;
    int length;
}Sourcefile;

typedef enum{
   Lint,Lfloat,Lconst,Lvoid,//声明
   Lif,Lelse,Lwhile,Lbreak,Lcontinue,Lreturn,Lident,//其余关键字，标识符
   Lplus,Lminus,Lmultiply,Ldivide,Lmodulo,//算数运算
   Lassign,Lequal,Lnequal,Lless,Lmore,Llequal,Lmequal,//关系
   Lnot,Land,Lor,//逻辑
   Lsemincolon,Lcomma,Llparent,Lrparent,Llbracket,Lrbracket,Llbrace,Lrbrace,//符号
   Lintlit,Lfloatlit,Lstrlit,//字面量
   Leof,Lerror
}TokenType;
//规定error情况如下：1.错误的字符串字面量(未闭合，缺少转义等)；2.无效数字(进制，1.2.3等)；3.注释未闭合;4.非法字符

typedef struct token{
   int line;
   char *lexeme;
   TokenType chartype;
}Token;

typedef enum{
    OPconstint,OPvar,OPreg,OPconstfloat,
    OPlabel,//用于划分基本块
    OPnull
}OPtype;

typedef enum{
    regint,regfloat,regvoid
}Regtype;

typedef enum{
    adsint,adsfloat
}Adstype;

typedef struct IRoperand{
    OPtype optype;
    int regid;
    int version;
    Regtype regtype;
    Adstype adstype;
    union{
        int labelads;//用于存储基本块编号
        int constint;
        float constfloat;
        int symbolads;
    }data;
}IRoperand;

typedef struct phi{
    IRoperand phiid;
    IRoperand *argset;
}phi;

typedef struct Phiset{
    phi *phicode;
    int phinum;
}Phiset;

typedef struct bblock{
    int blocklabel;//记录入口label，这个有需要的
    int startcode;//记录的是label的代码行
    int endcode;//记录的是tac
    int frontnum;
    int *front;
    int backnum;
    int *back;
    Phiset phiset;
}Bblock;

typedef struct cfg{
    int funclabel;
    Bblock *bblock;
    int blocknum;
    int *labelid;
    int *ifreach;//不可达分析
}CFG;

typedef enum{
    IRadd,IRmul,IRdiv,IRsub,IRmod,IRnull,
    IRload,IRstore,IRads,IRparam,IRequal,IRnequal,IRless,IRmore,IRlequal,IRmequal,//控制流
    IRmov,//初始化赋值
    IRgoto,IRlabel,IRbr,//控制
    IRcall,IRarg,IRreturn,//函数引用
    IRmemset
}IRop;

typedef struct Tac{
    IRop irop;
    IRoperand opd1;
    IRoperand opd2;
    IRoperand rst;

}Tac;

typedef struct Tacset{
    Tac *taccode;
    int codenum;
    int tacsize;
}Tacset;

extern Tacset tacset;

typedef struct Label{
    int *labelset;
    int labelidx;
    int labelsize;
}Label;//弱化labelset的作用，只是辅助查找表

typedef enum{
    Sint,Sfloat,Svoid
}basetype;

typedef struct{
    basetype base;
    int *dim;
    int ndim;
    int nfparam;
    bool ifconst;
    bool ifvar;
}SemType;

typedef struct Symbol Symbol;

typedef struct Symbol{
    SemType type;
    char *symname;
    int vn;
    union{
        struct{bool ifglobal;int offset;int constint;float constfloat;int *intarray;float *floatarray;bool isparam;int localid;bool inited;}var;
        struct{int *fparamset;int funclabel;int vregnum;CFG *funcfg;int localnum;}func;//用于定位函数块的位置
    }infor;
}Symbol;

typedef struct Symbolset{
    Symbol *sets;
    int symbolsize;
    int varsize;
    int *ifused;
}Symbolset;//全局符号表

typedef struct Symbolstack{
    int *stacks;//存指针，不要进行多余的Symbol声明了
    int top;//规定pos指向存储元素上端的一个空
    int stacksize;
}Symbolstack;//作用域栈(临时)

//先说明结点类型
typedef enum{
    Compunit,//做初始入口，即根节点
    Declstmt,Decl,//                    变量声明语句,Declstmt做主结点，decl处理多个变量的情况
    Funcdef,Funcfparam,Block,Funcall,//函数模块
    Lval,Arraysub,Initlist,//专门为数组设计的一些type
    Stmt,
    Ifstmt,//条件语句
    Whilestmt,//while语句,无for语句
    Returnstmt,Breakstmt,Continuestmt,//控制流
    Primaryexp,Exp,Unaryexp,Addexp,Multexp,Eqexp,Relexp,Assignexp,//单目，双目，赋值，函数实参和函数调用合并
    Condexp,Lorexp,Landexp,
    Intlit,Floatlit,Stringlit,//叶子结点，存放一些基本量,ident改为左值表达式
    Error//用来报错
}Nodetype;
//下面构建语法树结点
typedef struct ASTNode ASTNode;
typedef struct ASTNode{
    SemType semtype;//为ir分析和语义类型检查做准备的
    Nodetype nodetype;
    union{
        struct{}program;
        struct{}returnstmt;//ASTNode *returnexp;
        struct{}breakstmt;
        struct{}continuestmt;
        struct{}block;//中继节点
        struct{}stmt;
        struct{}exp;
        struct{}primaryexp;
        struct{}condexp;
        struct{ASTNode *funcname;}funcall;//child是形参列表
        struct{bool ifconst;char *vartype;}declstmt;//注意，这里的initexp可以是字面量，表达式
        struct{char *varname;ASTNode *dim;ASTNode *init;int symbolads;}decl;
        struct{}arraysub;//arraysub是一维的，它被压缩进了lval的dim里,孩子为空是允许的，表示未定，但有规则
        struct{}initlist;//这个结点的孩子(对，全是孩子)可以有两种形式，一种是initlist，它表示嵌套，另一种是表达式，表示值
        struct{char *functype;char *funcname;ASTNode *fparam;int definition;}funcdef;//child,挂block
        struct{}funcfparam;//其孩子是一系列的declstmt,因为形参是首次定义，应该用declstmt;
        struct{ASTNode *condexp;ASTNode *ifblock;ASTNode *elseblock;}ifstmt;
        struct{ASTNode *condexp;ASTNode *whileblock;}whilestmt;
        struct{char *op;}unaryexp;//ASTNode *expnode
        struct{char *op;ASTNode *lexp;ASTNode *rexp;}addexp;
        struct{char *op;ASTNode *lexp;ASTNode *rexp;}multexp;
        struct{char *op;ASTNode *lexp;ASTNode *rexp;}eqexp;
        struct{char *op;ASTNode *lexp;ASTNode *rexp;}relexp;
        struct{ASTNode *lval;ASTNode *rval;}assignexp;//ASTNode *lval;ASTNode *expnode;
        struct{char *op;ASTNode *lexp;ASTNode *rexp;}lorexp;
        struct{char *op;ASTNode *lexp;ASTNode *rexp;}landexp;
        struct{int constint;}intlit;
        struct{double constfloat;}floatlit;
        struct{char *stringlit;}stringlit;
        struct{char *lvalname;ASTNode *dim;int definition;}lval;//这里的ident明确使用在引用的情况下，其类型应该用符号表查找
    }nodedata;
    ASTNode *child;
    ASTNode *bro;

}ASTNode;

typedef struct Roughbb{
    Symbol **funcsymbolset;
    int *bbend;
    int funcnum;
    int volume;
}Roughbb;

typedef struct Marginal{
    int **mset;
    int *msize;
}Marginal;

#endif