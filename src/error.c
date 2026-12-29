/*! @file
  @brief
  exception classes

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
#include <string.h>
#include <stdarg.h>
//@endcond

/***** Local headers ********************************************************/
#include "mrubyc.h"

/***** Constat values *******************************************************/
#if !defined(MRBC_CLASS_NAME_BUF_SIZE)
# define MRBC_CLASS_NAME_BUF_SIZE 40
#endif

/***** Macros ***************************************************************/
/***** Typedefs *************************************************************/
/***** Function prototypes **************************************************/
/***** Local variables ******************************************************/
/***** Global variables *****************************************************/
/***** Local functions ******************************************************/
static mrbc_exception * sub_exception_new(struct VM *vm, struct RClass *exc_cls)
{
  // allocate memory for instance.
  mrbc_exception *ex = mrbc_alloc( vm, sizeof(mrbc_exception) );

  MRBC_INIT_OBJECT_HEADER( ex, "EX" );
  ex->cls = exc_cls;
  ex->method_id = 0;

  mrbc_callinfo *callinfo = vm->callinfo_tail;
  for( int i = 0; i < MRBC_EXCEPTION_CALL_NEST_LEVEL; i++ ) {
    if( callinfo ) {
      ex->call_nest[i] = callinfo->method_id;
      callinfo = callinfo->prev;
    } else {
      ex->call_nest[i] = 0;
    }
  }

  return ex;
}

/***** Global functions *****************************************************/
//================================================================
/*! constructor

  @param  vm		pointer to VM.
  @param  exc_cls	pointer to Exception class.
  @param  message	message.
  @param  len		message length or zero.
  @return		exception object.
*/
mrbc_value mrbc_exception_new(struct VM *vm, struct RClass *exc_cls, const void *message, int len )
{
  mrbc_exception *ex = sub_exception_new( vm, exc_cls );

  // in case of no message.
  if( !message ) {
    ex->message = 0;
    ex->message_size = 0;
    goto RETURN;
  }

  // in case of message is ""
  if( *(const char *)message == 0 ) {
    ex->message = (const uint8_t *)"";
    ex->message_size = 0;
    goto RETURN;
  }

  // in case of message in ROM.
  if( len == 0 ) {
    ex->message = message;
    ex->message_size = 0;
    goto RETURN;
  }

  // else, copy the message.
  uint8_t *buf = mrbc_alloc( vm, len+1 );

  memcpy( buf, message, len );
  buf[len] = 0;
  ex->message_size = len;
  ex->message = buf;

 RETURN:
  return mrbc_immediate_value(MRBC_TT_EXCEPTION, .exception = ex);
}


//================================================================
/*! constructor with allocated message buffer.

  @param  vm		pointer to VM.
  @param  exc_cls	pointer to Exception class.
  @param  message	message buffer.
  @param  len		message length.
  @return		exception object.
*/
mrbc_value mrbc_exception_new_alloc(struct VM *vm, struct RClass *exc_cls, const void *message, int len )
{
  mrbc_exception *ex = sub_exception_new( vm, exc_cls );

  ex->message_size = len;
  ex->message = message;

  return mrbc_immediate_value(MRBC_TT_EXCEPTION, .exception = ex);
}


//================================================================
/*! destructor

  @param  value		target.
*/
void mrbc_exception_delete(mrbc_value *value)
{
  if( value->exception->message_size ) {
    mrbc_raw_free( (void *)value->exception->message );
  }
  mrbc_raw_free( value->exception );
}


//================================================================
/*! raise exception

  @param  vm		pointer to VM.
  @param  exc_cls	pointer to Exception class or NULL.
  @param  msg		message or NULL.
  @note	(usage) mrbc_raise(vm, MRBC_CLASS(TypeError), "message here.");
*/
void mrbc_raise( struct VM *vm, struct RClass *exc_cls, const char *msg )
{
  if( vm ) {
    struct RClass *cls = exc_cls ? exc_cls : MRBC_CLASS(RuntimeError);
    const char msg_len = msg ? strlen(msg) : 0;

    mrbc_decref(&vm->exception);
    vm->exception = mrbc_exception_new( vm, cls, msg, msg_len );
    vm->flag_preemption = 2;

  } else {
    mrbc_printf("Exception: %s (%s)\n", msg ? msg : mrbc_symid_to_str(exc_cls->sym_id), mrbc_symid_to_str(exc_cls->sym_id));
  }
}


//================================================================
/*! raise exception like printf

  @param  vm		pointer to VM.
  @param  exc_cls	pointer to Exception class.
  @param  fstr		format string.
*/
void mrbc_raisef( struct VM *vm, struct RClass *exc_cls, const char *fstr, ... )
{
  static const int MESSAGE_INI_LEN = 32;
  va_list ap;
  va_start( ap, fstr );

  char *buf = 0;
  if( vm ) buf = mrbc_alloc( vm, MESSAGE_INI_LEN );

  if( buf ) {
    mrbc_vasprintf( &buf, MESSAGE_INI_LEN, fstr, ap );
    mrbc_decref(&vm->exception);
    vm->exception = mrbc_exception_new_alloc( vm,
                        exc_cls ? exc_cls : MRBC_CLASS(RuntimeError),
                        buf, strlen(buf) );
    vm->flag_preemption = 2;

  } else {
    // VM == NULL or ENOMEM
    mrbc_printf("Exception: ");
    mrbc_vprintf( fstr, ap );
    mrbc_printf(" (%s)\n", exc_cls ? mrbc_symid_to_str(exc_cls->sym_id) : "RuntimeError");
  }

  va_end( ap );
}


//================================================================
/*! clear raised exception

  @param  vm		pointer to VM.
*/
void mrbc_clear_exception( struct VM *vm )
{
  mrbc_decref(&vm->exception);
  mrbc_set_nil(&vm->exception);
  vm->flag_preemption = 0;
}


//================================================================
/*! display exception

  @param  v	pointer to Exception object.
*/
void mrbc_print_exception( const mrbc_value *v )
{
  if( mrbc_type(*v) != MRBC_TT_EXCEPTION ) return;

  const mrbc_exception *exc = v->exception;
  char namebuf[MRBC_CLASS_NAME_BUF_SIZE];

  mrbc_expand_sym_name(exc->cls->sym_id, namebuf, sizeof(namebuf));
  mrbc_printf("Exception: %s (%s)\n",
    (exc->message ? (char *)exc->message : namebuf), namebuf );
}


//================================================================
/*! display exception in vm.

  @param  vm	pointer to VM
*/
void mrbc_print_vm_exception( const struct VM *vm )
{
  if( mrbc_type(vm->exception) != MRBC_TT_EXCEPTION ) return;

  const mrbc_exception *exc = vm->exception.exception;
  char namebuf[MRBC_CLASS_NAME_BUF_SIZE];

  mrbc_expand_sym_name(exc->cls->sym_id, namebuf, sizeof(namebuf));
  mrbc_printf("Exception(vm_id=%d):", vm->vm_id );
  if( exc->method_id ) {
    mrbc_printf(" in `%s':", mrbc_symid_to_str(exc->method_id) );
  }
  mrbc_printf(" %s (%s)\n",
    (exc->message ? (char *)exc->message : namebuf), namebuf );

  for( int i = 0; i < MRBC_EXCEPTION_CALL_NEST_LEVEL; i++ ) {
    if( !exc->call_nest[i] ) return;
    mrbc_expand_sym_name(exc->call_nest[i], namebuf, sizeof(namebuf));
    mrbc_printf("\tin `%s'\n", namebuf );
  }
  mrbc_printf("\tin ...\n");
}



/***** Exception class ******************************************************/
//================================================================
/*! (method) new
 */
static void c_exception_new(struct VM *vm, mrbc_value v[], int argc)
{
  assert( mrbc_type(v[0]) == MRBC_TT_CLASS );

  mrbc_value value;
#if MRBC_USE_STRING
  if( argc == 1 && mrbc_type(v[1]) == MRBC_TT_STRING ) {
    value = mrbc_exception_new(vm, v[0].cls, mrbc_string_cstr(&v[1]), mrbc_string_size(&v[1]));
  } else {
#endif
    value = mrbc_exception_new(vm, v[0].cls, NULL, 0);
#if MRBC_USE_STRING
  }
#endif

  SET_RETURN(value);
}


#if MRBC_USE_STRING
//================================================================
/*! (method) message, to_s
 */
static void c_exception_message(struct VM *vm, mrbc_value v[], int argc)
{
  if( mrbc_type(v[0]) == MRBC_TT_CLASS ) {
    mrbc_object_inspect(vm, v, argc);
    return;
  }

  mrbc_value value;

  if( v[0].exception->message ) {
    value = mrbc_string_new( vm, v[0].exception->message, v[0].exception->message_size );
  } else {
    char namebuf[MRBC_CLASS_NAME_BUF_SIZE];

    mrbc_expand_sym_name(v[0].exception->cls->sym_id, namebuf, sizeof(namebuf));
    value = mrbc_string_new_cstr(vm, namebuf);
  }

  mrbc_decref( &v[0] );
  v[0] = value;
}
#endif


/* mruby/c Exception class hierarchy.

    Exception
      NoMemoryError
      NotImplementedError
      AbstractMethodError
      StandardError
        ArgumentError
        IndexError
        IOError
        NameError
          NoMethodError
	NoMatchingPatternError
        RangeError
        RuntimeError
        TypeError
        ZeroDivisionError
*/

/* MRBC_AUTOGEN_METHOD_TABLE
  FILE("_autogen_class_exception.h")

  CLASS("Exception")
  METHOD("new", c_exception_new )
#if MRBC_USE_STRING
  METHOD("message", c_exception_message )
  METHOD("to_s",    c_exception_message )
#endif

  CLASS("NoMemoryError            < Exception")
  CLASS("NotImplementedError      < Exception")
  CLASS("AbstractMethodError      < Exception")
  CLASS("StandardError            < Exception")
  CLASS("  ArgumentError          < StandardError")
  CLASS("  IndexError             < StandardError")
  CLASS("  IOError                < StandardError")
  CLASS("  NameError              < StandardError")
  CLASS("    NoMethodError        < NameError")
  CLASS("  NoMatchingPatternError < StandardError")
  CLASS("  RangeError             < StandardError")
  CLASS("  RuntimeError           < StandardError")
  CLASS("  TypeError              < StandardError")
  CLASS("  ZeroDivisionError      < StandardError")
*/
#include "_autogen_class_exception.h"
