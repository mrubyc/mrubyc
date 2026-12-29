/*! @file
  @brief
  Class related functions.

  <pre>
  Copyright (C) 2015-      Kyushu Institute of Technology.
  Copyright (C) 2015-2026  Shimane IT Open-Innovation Center.
  Copyright (C) 2026-      Shimane Institute for Industrial Technology.

  This file is distributed under BSD 3-Clause License.

  </pre>
*/

/***** Feature test switches ************************************************/
/***** System headers *******************************************************/
//@cond
#include "vm_config.h"
#include <stdint.h>
#include <string.h>
#include <assert.h>
//@endcond

/***** Local headers ********************************************************/
#include "mrubyc.h"

/***** Constant values ******************************************************/
/***** Macros ***************************************************************/
#define IS_CLASS_OR_MODULE(v) \
  (mrbc_type(v) == MRBC_TT_CLASS || mrbc_type(v) == MRBC_TT_MODULE)


/***** Typedefs *************************************************************/
/***** Function prototypes **************************************************/
/***** Local variables ******************************************************/
/***** Global variables *****************************************************/
/*! Builtin class table.

  @note must be same order as mrbc_vtype.
  @see mrbc_vtype in value.h
*/
mrbc_class * const mrbc_class_tbl[MRBC_TT_MAXVAL+1] = {
  MRBC_CLASS(NilClass),         // MRBC_TT_EMPTY     = 0,
  MRBC_CLASS(NilClass),         // MRBC_TT_NIL       = 1,
  MRBC_CLASS(FalseClass),       // MRBC_TT_FALSE     = 2,
  MRBC_CLASS(TrueClass),        // MRBC_TT_TRUE      = 3,
  MRBC_CLASS(Integer),          // MRBC_TT_INTEGER   = 4,
#if MRBC_USE_FLOAT
  MRBC_CLASS(Float),            // MRBC_TT_FLOAT     = 5,
#else
  0,                            // MRBC_TT_FLOAT     = 5,
#endif
  MRBC_CLASS(Symbol),           // MRBC_TT_SYMBOL    = 6,
  0,                            // MRBC_TT_CLASS     = 7,
  0,                            // MRBC_TT_MODULE    = 8,
  0,                            // MRBC_TT_OBJECT    = 9,
  MRBC_CLASS(Proc),             // MRBC_TT_PROC      = 10,
  MRBC_CLASS(Array),            // MRBC_TT_ARRAY     = 11,
#if MRBC_USE_STRING
  MRBC_CLASS(String),           // MRBC_TT_STRING    = 12,
#else
  0,                            // MRBC_TT_STRING    = 12,
#endif
  MRBC_CLASS(Range),            // MRBC_TT_RANGE     = 13,
  MRBC_CLASS(Hash),             // MRBC_TT_HASH      = 14,
  0,                            // MRBC_TT_EXCEPTION = 15,
};


/***** Signal catching functions ********************************************/
/***** Local functions ******************************************************/
//================================================================
/*! (internal use) traverse class tree.

  @param  cls		target class
  @param  nest_buf	nest buffer
  @param  nest_idx	nest buffer index
  @return mrbc_class *	next target class or NULL
*/
mrbc_class * mrbc_traverse_class_tree( mrbc_class *cls, mrbc_class *nest_buf[], int *nest_idx )
{
  cls = cls->super;

  if( cls == 0 ) {
    if( *nest_idx == 0 ) return 0;	// does not have super class.
    cls = nest_buf[--(*nest_idx)];	// rewind to the saved point.
    cls = cls->super;
  }

  // when alias module
  if( cls->flag_alias && cls->super ) {
    // save the branch point to nest_buf.
    if( *nest_idx >= MRBC_TRAVERSE_NEST_LEVEL ) {
      mrbc_printf("Warning: Module nest exceeds upper limit.\n");
    } else {
      nest_buf[(*nest_idx)++] = cls;
    }
  }

  return cls;
}


//================================================================
/*! (internal use) traverse class tree. skip that class.

  @param  nest_buf	nest buffer
  @param  nest_idx	nest buffer index
  @return mrbc_class *	previous target class or NULL
*/
mrbc_class * mrbc_traverse_class_tree_skip( mrbc_class *nest_buf[], int *nest_idx )
{
  if( *nest_idx == 0 ) return 0;	// does not have super class.
  return nest_buf[--(*nest_idx)];	// rewind to the saved point.
}


/***** Global functions *****************************************************/

//----------------------------------------------------------------
static mrbc_class * sub_define_class_or_module(struct VM *vm, const mrbc_class *outer, const char *name, mrbc_class *super, mrbc_vtype vtype)
{
  mrbc_sym sym_id = mrbc_str_to_symid(name);
  if( sym_id < 0 ) {
    mrbc_raise(vm, MRBC_CLASS(Exception), "Overflow MAX_SYMBOLS_COUNT");
    return NULL;
  }

  // already defined?
  const mrbc_value *val = outer ?
    mrbc_get_class_const( outer, sym_id ) : mrbc_get_const(sym_id);

  if( val ) {
    if( mrbc_type(*val) != vtype ) {	// is not TT_CLASS or TT_MODULE
      mrbc_raisef(vm, MRBC_CLASS(TypeError), "%s is not a %s", name,
		  vtype == MRBC_TT_CLASS ? "class" : "module");
      return NULL;
    }
    return val->cls;
  }

  // create a new class/module.
  mrbc_class *cls = mrbc_raw_alloc_no_free( sizeof(mrbc_class) );
  mrbc_sym sym_id1 = sym_id;

  if( outer ) {
    char buf[MRBC_NESTED_SYMBOL_BUF_LEN];

    mrbc_make_nested_symbol_s( buf, outer->sym_id, sym_id );
    sym_id1 = mrbc_symbol( mrbc_symbol_new( vm, buf ));
  }

  *cls = (mrbc_class){
    .sym_id = sym_id1,
    .flag_module = (vtype == MRBC_TT_MODULE),
    .super = super,
#if defined(MRBC_DEBUG)
    .name = name,
#endif
  };
#if defined(MRBC_DEBUG)
  if( vtype == MRBC_TT_CLASS ) {
    cls->obj_mark_[0] = 'C';
    cls->obj_mark_[1] = 'L';
  } else {
    cls->obj_mark_[0] = 'M';
    cls->obj_mark_[1] = 'O';
  }
#endif
  mrbc_kv_init_handle( vm, &cls->ivar, 0 );

  // register to global constant
  if( outer ) {
    mrbc_set_class_const( outer, sym_id, &mrbc_immediate_value(vtype, .cls = cls) );
  } else {
    mrbc_set_const( sym_id, &mrbc_immediate_value(vtype, .cls = cls) );
  }

  return cls;
}


//================================================================
/*! define class

  @param  vm		pointer to vm.
  @param  name		class name.
  @param  super		super class.
  @return		pointer to defined class.
*/
mrbc_class * mrbc_define_class(struct VM *vm, const char *name, mrbc_class *super)
{
  return sub_define_class_or_module( vm, NULL, name,
    (super ? super : MRBC_CLASS(Object)), MRBC_TT_CLASS );
}


//================================================================
/*! define nested class

  @param  vm		pointer to vm.
  @param  outer		outer class
  @param  name		class name.
  @param  super		super class.
  @return		pointer to defined class.
*/
mrbc_class * mrbc_define_class_under(struct VM *vm, const mrbc_class *outer, const char *name, mrbc_class *super)
{
  return sub_define_class_or_module( vm, outer, name,
    (super ? super : MRBC_CLASS(Object)), MRBC_TT_CLASS );
}


//================================================================
/*! define module

  @param  vm		pointer to vm.
  @param  name		module name.
  @return		pointer to defined module.
*/
mrbc_class * mrbc_define_module(struct VM *vm, const char *name)
{
  return sub_define_class_or_module( vm, NULL, name, NULL, MRBC_TT_MODULE );
}


//================================================================
/*! define nested module

  @param  vm		pointer to vm.
  @param  outer		outer module
  @param  name		module name.
  @return		pointer to defined module.
*/
mrbc_class * mrbc_define_module_under(struct VM *vm, const mrbc_class *outer, const char *name)
{
  return sub_define_class_or_module( vm, outer, name, NULL, MRBC_TT_MODULE);
}


//================================================================
/*! insert method entry.

  @param  vm		pointer to vm.
  @param  cls		target class.
  @param  sym_id	method name's symbol ID.
  @return		pointer to method entry.
*/
mrbc_method * mrbc_method_table_insert_entry( struct VM *vm, mrbc_class *cls, mrbc_sym sym_id )
{
  assert( cls->flag_nomethod == 0 );

  int method_idx = 0;

  // allocate method table, if need.
  if( cls->methods == NULL ) {
    assert( cls->num_methods == 0 );
    cls->methods = mrbc_alloc( vm, sizeof(mrbc_method) );
    goto DONE;
  }

  // Search for the insertion position in the sorted method table.
  for(; method_idx < cls->num_methods; method_idx++ ) {
    if( cls->methods[method_idx].sym_id == sym_id ) {
      return &cls->methods[method_idx];		// Duplicate method name found.
    }
    if( cls->methods[method_idx].sym_id > sym_id ) break;
  }

  // allocates space for a new method entry.
  cls->methods = mrbc_realloc( vm, cls->methods, sizeof(mrbc_method) * (cls->num_methods+1) );
  for( int i = cls->num_methods; i > method_idx; i-- ) {
    cls->methods[i] = cls->methods[i-1];
  }

 DONE:
  cls->num_methods++;
  cls->methods[method_idx].sym_id = 0;
  return &cls->methods[method_idx];
}


//================================================================
/*! define method.

  @param  vm		pointer to vm.
  @param  cls		target class.
  @param  name		method name.
  @param  cfunc		pointer to function.
*/
void mrbc_define_method(struct VM *vm, mrbc_class *cls, const char *name, mrbc_func_t cfunc)
{
  if( cls == NULL ) cls = MRBC_CLASS(Object);	// set default to Object.
  if( cls->flag_nomethod ) {
    mrbc_raisef(vm, MRBC_CLASS(NotImplementedError),
		"Adding methods to the %s class is not supported",
		mrbc_symid_to_str(cls->sym_id));
    return;
  }

  mrbc_sym sym_id = mrbc_str_to_symid( name );
  if( sym_id < 0 ) {
    mrbc_raise(vm, MRBC_CLASS(Exception), "Overflow MAX_SYMBOLS_COUNT");
    return;
  }

  mrbc_method *m = mrbc_method_table_insert_entry( vm, cls, sym_id );
  if( m->sym_id == sym_id && !m->c_func ) {
    mrbc_irep_inc_dec_ref( m->irep, -1 );
  }
  *m = (mrbc_method){
    .type = 'm',
    .c_func = 1,
    .sym_id = sym_id,
    .func = cfunc,
  };
}


//================================================================
/*! define method by method list.

  @param  vm            pointer to vm.
  @param  cls           target class.
  @param  list          method list.
  @param  n_of_methods  num of methods in the list.

<b>Code example</b>
  @code
  static const struct MRBC_DEFINE_METHOD_LIST method_list[] = {
    { "method1", c_method1 },
    { "method2", c_method2 },
    // ...
  };

  mrbc_class *cls = mrbc_define_class(0, "MyClass", 0);
  mrbc_define_method_list(0, cls, method_list, sizeof(method_list)/sizeof(method_list[0]));
  @endcode

  @details
  This function is used to define multiple methods at once.
  It is useful for defining many methods.
*/
void mrbc_define_method_list(struct VM *vm, mrbc_class *cls, const struct MRBC_DEFINE_METHOD_LIST list[], int n_of_methods)
{
  for( int i = 0; i < n_of_methods; i++ ) {
    mrbc_define_method(vm, cls, list[i].name, list[i].cfunc);
  }
}


//================================================================
/*! instance constructor

  @param  vm    Pointer to VM.
  @param  cls	Pointer to Class (mrbc_class).
  @param  size	size of additional data.
  @return       mrbc_instance object.
*/
mrbc_value mrbc_instance_new(struct VM *vm, mrbc_class *cls, int size)
{
  mrbc_instance *instance = mrbc_alloc(vm, sizeof(mrbc_instance) + size);

  *instance = (mrbc_instance){
    MRBC_INIT_OBJECT_HEADER_DI(IN)
    .cls = cls,
    .ivar = MRBC_KVH_INITIALIZER(vm),
  };

  return mrbc_immediate_value(MRBC_TT_OBJECT, .instance = instance);
}


//================================================================
/*! instance destructor

  @param  v	pointer to target value
*/
void mrbc_instance_delete(mrbc_value *v)
{
  assert( mrbc_type(*v) == MRBC_TT_OBJECT );

#if MRBC_INSTANCE_DESTRUCTOR
  mrbc_class *cls = v->instance->cls;
  if( !cls->flag_builtin && cls->destructor ) cls->destructor( v );
#endif

  mrbc_kv_delete_data( &v->instance->ivar );
  mrbc_raw_free( v->instance );
}


//================================================================
/*! instance variable setter

  @param  target	target object or class.
  @param  sym_id	key symbol ID.
  @param  v		pointer to value.
  @return		error code.
*/
int mrbc_instance_setiv(mrbc_value *target, mrbc_sym sym_id, mrbc_value *v)
{
  mrbc_kv_handle *kvh;

  assert(mrbc_type(*target) == MRBC_TT_CLASS ||
	 mrbc_type(*target) == MRBC_TT_OBJECT);

  if( mrbc_type(*target) == MRBC_TT_CLASS ) {
    if( target->cls->flag_builtin ) return E_NOTIMP_ERROR;
    kvh = &target->cls->ivar;
  } else {
    kvh = &target->instance->ivar;
  }

  mrbc_incref(v);
  mrbc_kv_set( kvh, sym_id, v );

  return 0;
}


//================================================================
/*! instance variable getter

  @param  target	target object or class.
  @param  sym_id	key symbol ID.
  @return		value.
*/
mrbc_value mrbc_instance_getiv(mrbc_value *target, mrbc_sym sym_id)
{
  mrbc_kv_handle *kvh;

  assert(mrbc_type(*target) == MRBC_TT_CLASS ||
	 mrbc_type(*target) == MRBC_TT_OBJECT);

  if( mrbc_type(*target) == MRBC_TT_CLASS ) {
    if( target->cls->flag_builtin ) return mrbc_nil_value();
    kvh = &target->cls->ivar;
  } else {
    kvh = &target->instance->ivar;
  }

  mrbc_value *v = mrbc_kv_get( kvh, sym_id );
  if( !v ) return mrbc_nil_value();

  mrbc_incref(v);
  return *v;
}


//================================================================
/*! Check the class is the class of object.

  @param  obj	target object
  @param  tcls	target class
  @return	result
*/
int mrbc_obj_is_kind_of( const mrbc_value *obj, const mrbc_class *tcls )
{
  mrbc_class *cls = mrbc_find_class_by_object( obj );
  mrbc_class *nest_buf[MRBC_TRAVERSE_NEST_LEVEL];
  int nest_idx = 0;

  while( cls != tcls ) {
    cls = mrbc_traverse_class_tree( cls, nest_buf, &nest_idx );
    if( !cls ) return 0;
    if( cls->flag_alias ) cls = cls->aliased;
  }

  return 1;
}


//================================================================
/*! find method

  @param  r_method	pointer to mrbc_method to return values.
  @param  cls		search class or module.
  @param  sym_id	search symbol id.
  @return		pointer to class if found, otherwise NULL.
*/
mrbc_class * mrbc_find_method( mrbc_method *r_method, mrbc_class *cls, mrbc_sym sym_id )
{
  mrbc_class *nest_buf[MRBC_TRAVERSE_NEST_LEVEL];
  int nest_idx = 0;
  int flag_module = cls->flag_module;
  mrbc_class *cls_save = cls;

  if( cls->flag_alias ) {
    if( cls->super ) nest_buf[nest_idx++] = cls;
    cls = cls->aliased;
  }

  while( 1 ) {
    int right, left;
    assert( !cls->flag_alias );
    if( cls->flag_nomethod ) goto next_class;

    // search the method table
    if( cls->num_methods == 0 ) goto search_builtin_method;
    right = cls->num_methods - 1;
    left = 0;
    while( left < right ) {
      int mid = (left + right) / 2;
      if( cls->methods[mid].sym_id < sym_id ) {
        left = mid + 1;
      } else {
        right = mid;
      }
    }
    if( cls->methods[right].sym_id == sym_id ) {
      *r_method = cls->methods[right];
      break;		// found target.
    }

  search_builtin_method:;
    struct RBuiltinClass *c = (struct RBuiltinClass *)cls;
    if( c->num_builtin_methods == 0 ) goto next_class;
    right = c->num_builtin_methods - 1;
    left = 0;
    while( left < right ) {
      int mid = (left + right) / 2;
      if( c->method_symbols[mid] < sym_id ) {
        left = mid + 1;
      } else {
        right = mid;
      }
    }
    if( c->method_symbols[right] == sym_id ) {
      *r_method = (mrbc_method){
        .type = 'm',
        .c_func = 2,
        .sym_id = sym_id,
        .func = c->method_functions[right],
      };
      break;		// found target.
    }

  next_class:
    cls = mrbc_traverse_class_tree( cls, nest_buf, &nest_idx );
    if( cls == NULL ) {
      if( !flag_module ) return NULL;
      cls = MRBC_CLASS(Object);
      flag_module = 0;
    }
    cls_save = cls;
    if( cls->flag_alias ) {
      cls = cls->aliased;
    }
  }  // loop next.

  return cls_save;
}


//================================================================
/*! get class by name

  @param  name		class name.
  @return		pointer to class object.
*/
mrbc_class * mrbc_get_class_by_name( const char *name )
{
  mrbc_sym sym_id = mrbc_search_symid(name);
  if( sym_id < 0 ) return NULL;

  mrbc_value *obj = mrbc_get_const(sym_id);
  if( obj == NULL ) return NULL;
  if( !IS_CLASS_OR_MODULE(*obj) ) return NULL;

  return obj->cls;
}


//================================================================
/*! (BETA) Call any method of the object, but written by C.

  @param  vm		pointer to vm.
  @param  v		see below example.
  @param  argc		see below example.
  @param  recv		pointer to receiver.
  @param  method_name	method name.
  @param  n_params	num of params.

<b>Examples</b>
@code
  // (Integer).to_s(16)
  static void c_integer_to_s(struct VM *vm, mrbc_value v[], int argc)
  {
    mrbc_value *recv = &v[1];	// expect Integer.
    mrbc_value arg1 = mrbc_integer_value(16);
    mrbc_value ret = mrbc_send( vm, v, argc, recv, "to_s", 1, &arg1 );
    SET_RETURN(ret);
  }
@endcode
*/
mrbc_value mrbc_send( struct VM *vm, mrbc_value *v, int argc,
        mrbc_value *recv, const char *method_name, int n_params, ... )
{
  mrbc_method method;
  mrbc_class *cls = mrbc_find_class_by_object(recv);
  mrbc_sym sym_id = mrbc_str_to_symid(method_name);

  if( mrbc_find_method( &method, cls, sym_id ) == 0 ) {
    mrbc_raisef(vm, MRBC_CLASS(NoMethodError), "undefined method '%s' for %s",
                method_name, mrbc_symid_to_str(cls->sym_id) );
    goto ERROR;
  }
  if( !method.c_func ) {
    mrbc_raisef(vm, MRBC_CLASS(NotImplementedError),
                "Method needs to be C function. '%s' for %s",
                method_name, mrbc_symid_to_str(cls->sym_id) );
    goto ERROR;
  }

  // create call stack.
  mrbc_value *regs = v + argc + 2;
  mrbc_decref( &regs[0] );
  regs[0] = *recv;
  mrbc_incref(recv);

  va_list ap;
  va_start(ap, n_params);
  int i;
  for( i = 1; i <= n_params; i++ ) {
    mrbc_decref( &regs[i] );
    regs[i] = *va_arg(ap, mrbc_value *);
  }
  mrbc_decref( &regs[i] );
  mrbc_set_nil( &regs[i] );
  va_end(ap);

  // call method.
  vm->callee_sym_id = sym_id;
  method.func(vm, regs, n_params);
  mrbc_value ret = regs[0];

  for(; i >= 0; i-- ) {
    mrbc_set_tt(&regs[i], MRBC_TT_EMPTY);
  }

  return ret;

 ERROR:
  return mrbc_nil_value();
}


//================================================================
/*! (method) Ineffect operator / method
*/
void c_ineffect(struct VM *vm, mrbc_value v[], int argc)
{
  // nothing to do.
}


//================================================================
/*! Run mrblib, which is mruby bytecode

  @param  bytecode	bytecode (.mrb file)
  @return		dummy yet.
*/
int mrbc_run_mrblib(const void *bytecode)
{
  // instead of mrbc_vm_open()
  mrbc_vm *vm = mrbc_vm_new( MAX_REGS_SIZE );

  if( mrbc_load_mrb(vm, bytecode) ) {
    mrbc_print_vm_exception(vm);
    mrbc_decref(&vm->exception);
    mrbc_vm_close(vm);
    return 2;
  }

  int ret;

  mrbc_vm_begin(vm);
  do {
    ret = mrbc_vm_run(vm);
  } while( ret == 0 );
  mrbc_vm_end(vm);
  mrbc_vm_close(vm);

  return ret;
}

#define MRBC_DEFINE_BUILTIN_CLASS_TABLE
#include "_autogen_builtin_class.h"
#undef MRBC_DEFINE_BUILTIN_CLASS_TABLE


//================================================================
/*! initialize all classes.
 */
void mrbc_init_class(void)
{
  mrbc_init_class_c();
  mrbc_init_class_mrblib();
}


//================================================================
/*! Initialize built-in classes (scheduler-related classes excluded).
 */
void mrbc_init_class_c(void)
{
  for( int i = 0; i < sizeof(MRBC_BuiltinClass)/sizeof(struct MRBC_BuiltinClass); i++ ) {
    mrbc_value vcls;

    vcls.cls = MRBC_BuiltinClass[i].cls;
    vcls.cls->super = MRBC_BuiltinClass[i].super;
    if( !vcls.cls->flag_nomethod ) {
      vcls.cls->num_methods = 0;
      vcls.cls->methods = NULL;
    }
    mrbc_set_tt( &vcls, vcls.cls->flag_module ? MRBC_TT_MODULE : MRBC_TT_CLASS);

    mrbc_set_const( vcls.cls->sym_id, &vcls );
  }

#if MRBC_USE_MATH
  mrbc_init_module_math();
#endif
}


//================================================================
/*! Initialize Ruby-implemented classes
 */
void mrbc_init_class_mrblib(void)
{
  extern const uint8_t mrblib_bytecode[];
  mrbc_run_mrblib(mrblib_bytecode);
}
