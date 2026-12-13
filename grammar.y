/*
 * ito grammar 
 * verify with: bison -Wcounterexamples -Werror -o /dev/null grammar.y
 *
 * lexer should insert ';' at newline/EOF after:
 *   IDENT INT FLOAT CHAR STRING STRING_TAIL true false null ) ] } ? return fail yield break continue
 *
 * this rule is pretty much stolen from go
 */

%token IDENT INT FLOAT CHAR STRING
/* Split "a${x}b${y}c" into HEAD expr MID expr TAIL. */
%token STRING_HEAD STRING_MID STRING_TAIL
%token KW_OPERATOR KW_PUB KW_IMPORT KW_AS KW_CONST KW_STRUCT KW_ENUM KW_PROC KW_THREAD KW_MUT
%token KW_IF KW_ELSE KW_WHILE KW_FOR KW_IN KW_MATCH
%token KW_RETURN KW_FAIL KW_YIELD KW_BREAK KW_CONTINUE KW_DEFER
%token KW_RACE KW_JOIN KW_SPAWN KW_AWAIT
%token KW_TRUE KW_FALSE KW_NULL
%token COLON_EQ ARROW PLUS_EQ MINUS_EQ STAR_EQ SLASH_EQ
%token EQ_EQ BANG_EQ LT_EQ GT_EQ AND_AND OR_OR

/* A trailing else belongs to the innermost function signature. */
%precedence SUCCESS_ONLY
%precedence KW_ELSE
%left OR_OR
%left AND_AND
%left EQ_EQ BANG_EQ
%left '<' LT_EQ '>' GT_EQ
%left '+' '-'
%left '*' '/' '%'
%right UNARY

%%

program
    : opt_terms decl_list
    ;

opt_terms
    : /* empty */
    | opt_terms ';'
    ;

decl_list
    : /* empty */
    | decl_list decl opt_terms
    ;

decl
    : import_decl
    | module_item
    | KW_PUB module_item
    ;

module_item
    : const_decl
    | struct_decl
    | enum_decl
    | proc_decl
    | thread_decl
    | operator_decl
    ;

import_decl
    : KW_IMPORT import_path ';'
    | KW_IMPORT import_path KW_AS IDENT ';'
    | KW_IMPORT import_path '{' opt_terms import_items '}' ';'
    ;

import_path
    : IDENT
    | import_path '.' IDENT
    ;

import_items
    : /* empty */
    | import_item
    | import_item ',' opt_terms import_items
    ;

import_item
    : IDENT
    | IDENT KW_AS IDENT
    ;

const_decl
    : KW_CONST IDENT ':' type '=' expr ';'
    | KW_CONST IDENT '=' expr ';'
    ;

struct_decl
    : KW_STRUCT IDENT '{' opt_terms struct_fields '}' ';'
    ;

struct_fields
    : /* empty */
    | struct_fields struct_field field_sep
    ;

field_sep
    : ';' opt_terms
    | ',' opt_terms
    ;

struct_field
    : IDENT ':' type
    | IDENT ':' type '=' expr
    ;

enum_decl
    : KW_ENUM IDENT '{' opt_terms enum_variants '}' enum_includes ';'
    | KW_ENUM IDENT '=' type_name enum_includes ';'
    ;

enum_includes
    : /* empty */
    | enum_includes '|' type_name
    ;

enum_variants
    : /* empty */
    | enum_variant
    | enum_variant variant_sep enum_variants
    ;

variant_sep
    : ',' opt_terms
    | ';' opt_terms
    ;

enum_variant
    : IDENT
    | IDENT '(' variant_payload ')'
    ;

variant_payload
    : type_list
    | named_payload_list
    ;

type_list
    : type
    | type_list ',' type
    ;

named_payload_list
    : IDENT ':' type
    | named_payload_list ',' IDENT ':' type
    ;

operator_decl
    : KW_OPERATOR binary_op '(' operand ',' operand ')' operator_body ';'
    | KW_OPERATOR '-' '(' operand ')' operator_body ';'
    | KW_OPERATOR '-' '(' operand ',' operand ')' operator_body ';'
    ;

operator_body
    : value_type block
    | KW_PROC '(' function_params ')' function_body
    | KW_THREAD '(' function_params ')' function_body
    ;

operand
    : IDENT ':' type
    ;

binary_op
    : '+' | '*' | '/' | '%'
    | EQ_EQ | BANG_EQ | '<' | '>' | LT_EQ | GT_EQ
    ;

proc_decl
    : KW_PROC function_decl
    ;

thread_decl
    : KW_THREAD function_decl
    ;

function_decl
    : IDENT '(' param_list ')' function_body ';'
    | IDENT '.' IDENT '(' method_params ')' function_body ';'
    ;

/* Delay the choice between a map result and the body until after '{'.
 * A local declaration starts the same way, but requires an initializer. */
function_body
    : block
    | KW_ELSE type_name block
    | result_type block
    | result_type KW_ELSE type_name block
    | KW_PROC '(' function_params ')' function_body
    | KW_THREAD '(' function_params ')' function_body
    ;

result_type
    : value_type
    | '(' type_list ')'
    ;

/* Sema checks the receiver name (self) and explicit pointer type. */
method_params
    : param_list
    | receiver
    | receiver ',' params
    ;

receiver
    : IDENT
    | KW_MUT IDENT
    ;

param_list
    : /* empty */
    | params
    ;

params
    : param
    | param ',' params
    | default_params
    ;

default_params
    : IDENT ':' type '=' expr
    | default_params ',' IDENT ':' type '=' expr
    ;

param
    : IDENT ':' type
    | KW_MUT IDENT ':' type
    ;

opt_ret_type
    : success_type %prec SUCCESS_ONLY
    | success_type KW_ELSE type_name
    ;

success_type
    : /* empty */
    | type
    | '(' type_list ')'
    ;

type
    : value_type
    | KW_PROC '(' function_params ')' opt_ret_type
    | KW_THREAD '(' function_params ')' opt_ret_type
    ;

type_name
    : IDENT
    | IDENT '.' IDENT
    ;

value_type
    : base_type
    | base_type '?'
    ;

/* Keep the colon in the shared prefix with typed local declarations. */
map_entry_type
    : IDENT ':' type
    | IDENT '.' IDENT ':' type
    | '*' map_entry_type
    ;

base_type
    : type_name
    | IDENT '(' opt_ret_type ')' /* Thread is the only type constructor for now. */
    | '[' type ']'
    | '{' opt_terms map_entry_type '}'
    | '*' base_type
    | '*' '(' type ')'
    ;

function_params
    : /* empty */
    | function_types
    ;

function_types
    : function_param
    | function_types ',' function_param
    ;

function_param
    : type
    | KW_MUT type
    ;

block
    : '{' opt_terms '}'
    | '{' opt_terms stmt_list '}'
    ;

stmt_list
    : stmt opt_terms
    | stmt_list stmt opt_terms
    ;

stmt
    : var_decl ';'
    | assign_stmt ';'
    | action handler ';'
    | if_stmt ';'
    | while_stmt ';'
    | for_stmt ';'
    | match_stmt ';'
    | KW_RETURN ';'
    | KW_RETURN rhs ';'
    | KW_FAIL expr ';'
    | KW_YIELD ';'
    | KW_YIELD expr ';'
    | KW_BREAK ';'
    | KW_CONTINUE ';'
    | KW_DEFER call ';'
    | KW_DEFER block ';'
    | block ';'
    ;

var_decl
    : typed_var_list '=' rhs
    ;

typed_var_list
    : IDENT ':' type
    | typed_var_list ',' IDENT ':' type
    ;

/* Sema checks assignability, identifiers for := and suspending RHSs,
 * mut only on proc parameters, and fallibility of handled calls. */
assign_stmt
    : target compound_assign_op expr
    | targets COLON_EQ rhs
    | targets '=' rhs
    ;

targets
    : target
    | targets ',' target
    ;

target
    : postfix_no_brace
    | '*' target
    ;

rhs
    : expr_list handler
    | suspension handler
    ;

handler
    : /* empty */
    | KW_ELSE KW_FAIL
    | KW_ELSE IDENT block
    | KW_ELSE block
    ;

action
    : expr_no_brace
    | suspension
    ;

/* A suspension occupies the whole action or RHS, never a subexpression. */
suspension
    : KW_AWAIT postfix_no_brace /* thread call or typed handle, checked by sema */
    | KW_JOIN block
    | KW_RACE block
    | KW_RACE '{' opt_terms race_arms '}'
    ;

call
    : postfix_no_brace '(' arg_list ')'
    ;

compound_assign_op
    : PLUS_EQ
    | MINUS_EQ
    | STAR_EQ
    | SLASH_EQ
    ;

if_stmt
    : KW_IF expr_no_brace block opt_else
    | KW_IF IDENT COLON_EQ expr_no_brace block binding_else
    ;

/* Only a fallible binding can name an error. */
binding_else
    : opt_else
    | KW_ELSE IDENT block
    ;

opt_else
    : /* empty */
    | KW_ELSE block
    | KW_ELSE if_stmt
    ;

while_stmt
    : KW_WHILE expr_no_brace block
    | KW_WHILE IDENT COLON_EQ expr_no_brace block
    ;

for_stmt
    : KW_FOR iteration_var KW_IN expr_no_brace block
    | KW_FOR IDENT ',' iteration_var KW_IN expr_no_brace block
    ;

iteration_var
    : IDENT
    | KW_MUT IDENT
    ;

match_stmt
    : KW_MATCH expr_no_brace '{' opt_terms match_arms '}'
    ;

match_arms
    : /* empty */
    | match_arms match_arm arm_sep
    ;

arm_sep
    : ',' opt_terms
    | ';' opt_terms
    ;

match_arm
    : pattern ARROW action handler
    | pattern ARROW block
    ;

variant_name
    : IDENT '.' IDENT
    | IDENT '.' IDENT '.' IDENT
    ;

pattern
    : IDENT
    | variant_name
    | variant_name '(' pattern_bindings ')'
    | CHAR
    | INT
    | STRING
    | KW_TRUE
    | KW_FALSE
    | KW_NULL
    ;

pattern_bindings
    : IDENT
    | pattern_bindings ',' IDENT
    ;

expr
    : expr OR_OR expr
    | expr AND_AND expr
    | expr EQ_EQ expr
    | expr BANG_EQ expr
    | expr '<' expr
    | expr LT_EQ expr
    | expr '>' expr
    | expr GT_EQ expr
    | expr '+' expr
    | expr '-' expr
    | expr '*' expr
    | expr '/' expr
    | expr '%' expr
    | '!' expr %prec UNARY
    | '-' expr %prec UNARY
    | '*' expr %prec UNARY
    | '&' IDENT
    | '&' type_name braced_lit
    | KW_SPAWN call
    | postfix_expr
    ;

/* Parenthesize struct literals in control heads to distinguish the block. */
expr_no_brace
    : expr_no_brace OR_OR expr_no_brace
    | expr_no_brace AND_AND expr_no_brace
    | expr_no_brace EQ_EQ expr_no_brace
    | expr_no_brace BANG_EQ expr_no_brace
    | expr_no_brace '<' expr_no_brace
    | expr_no_brace LT_EQ expr_no_brace
    | expr_no_brace '>' expr_no_brace
    | expr_no_brace GT_EQ expr_no_brace
    | expr_no_brace '+' expr_no_brace
    | expr_no_brace '-' expr_no_brace
    | expr_no_brace '*' expr_no_brace
    | expr_no_brace '/' expr_no_brace
    | expr_no_brace '%' expr_no_brace
    | '!' expr_no_brace %prec UNARY
    | '-' expr_no_brace %prec UNARY
    | '*' expr_no_brace %prec UNARY
    | '&' IDENT
    | KW_SPAWN call
    | postfix_no_brace
    ;

postfix_expr
    : primary_expr
    | postfix_expr '(' arg_list ')'
    | postfix_expr '[' expr ']'
    | postfix_expr '.' IDENT
    | postfix_expr '.' IDENT braced_lit /* qualified type literal */
    ;

postfix_no_brace
    : IDENT
    | other_postfix
    ;

/* Keep IDENT '.' IDENT intact until ':' distinguishes a qualified map key. */
other_postfix
    : primary_no_brace
    | call
    | postfix_no_brace '[' expr ']'
    | IDENT '.' IDENT
    | other_postfix '.' IDENT
    ;

arg_list
    : /* empty */
    | arguments
    ;

arguments
    : argument
    | arguments ',' argument
    ;

argument
    : expr
    | KW_MUT expr
    ;

expr_list
    : expr
    | expr_list ',' expr
    ;

primary_expr
    : IDENT
    | primary_no_brace
    | IDENT braced_lit
    | braced_lit
    ;

primary_no_brace
    : INT
    | FLOAT
    | CHAR
    | STRING
    | STRING_HEAD interpolations STRING_TAIL
    | KW_TRUE
    | KW_FALSE
    | KW_NULL
    | '(' expr ')'
    | array_lit
    ;

interpolations
    : expr
    | interpolations STRING_MID expr
    ;

race_arms
    : race_arm
    | race_arms race_arm
    ;

race_arm
    : call ARROW variant_name arm_sep
    ;

array_lit
    : '[' opt_terms ']'
    | '[' opt_terms array_elems opt_trailing_comma ']'
    ;

array_elems
    : expr
    | array_elems ',' opt_terms expr
    ;

braced_lit
    : '{' opt_terms '}'
    | '{' opt_terms braced_lit_fields opt_trailing_comma '}'
    ;

braced_lit_fields
    : braced_lit_field
    | braced_lit_fields ',' opt_terms braced_lit_field
    ;

braced_lit_field
    : expr ':' expr
    ;

opt_trailing_comma
    : /* empty */
    | ',' opt_terms
    ;

%%
