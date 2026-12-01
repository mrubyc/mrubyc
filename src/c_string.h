/*! @file
  @brief
  mruby/c String class

  <pre>
  Copyright (C) 2015-      Kyushu Institute of Technology.
  Copyright (C) 2015-2026  Shimane IT Open-Innovation Center.
  Copyright (C) 2026-      Shimane Institute for Industrial Technology.

  This file is distributed under BSD 3-Clause License.

  </pre>
*/

#ifndef MRBC_SRC_C_STRING_H_
#define MRBC_SRC_C_STRING_H_

/***** Feature test switches ************************************************/
/***** System headers *******************************************************/
//@cond
#include "vm_config.h"
#include <stdint.h>
#include <string.h>
//@endcond

/***** Local headers ********************************************************/
#include "value.h"
#include "vm.h"

#ifdef __cplusplus
extern "C" {
#endif
/***** Constant values ******************************************************/
#if !defined(MRBC_STRING_SIZE_T)
#define MRBC_STRING_SIZE_T uint16_t
#endif

/***** Macros ***************************************************************/
#define RSTRING_LEN(str)	mrbc_string_size(&str)
#define RSTRING_PTR(str)	mrbc_string_cstr(&str)

/***** Typedefs *************************************************************/
//================================================================
/*!@brief
  String object.

  @extends RBasic
*/
typedef struct RString {
  MRBC_OBJECT_HEADER;

  MRBC_STRING_SIZE_T size;	//!< string length.
  uint8_t *data;		//!< pointer to allocated buffer.

} mrbc_string;


/***** Global variables *****************************************************/
/***** Function prototypes **************************************************/
//@cond
mrbc_value mrbc_string_new(mrbc_vm *vm, const void *src, int len);
mrbc_value mrbc_string_new_alloc(mrbc_vm *vm, void *buf, int len);
void mrbc_string_delete(mrbc_value *str);
void mrbc_string_clear(mrbc_value *str);
mrbc_value mrbc_string_dup(mrbc_vm *vm, mrbc_value *s1);
mrbc_value mrbc_string_add(mrbc_vm *vm, const mrbc_value *s1, const mrbc_value *s2);
int mrbc_string_append(mrbc_value *s1, const mrbc_value *s2);
int mrbc_string_append_cbuf(mrbc_value *s1, const void *s2, int len2);
int mrbc_string_index(const mrbc_value *src, const mrbc_value *pattern, int offset);
int mrbc_string_strip(mrbc_value *src, int mode);
int mrbc_string_chomp(mrbc_value *src);
int mrbc_string_upcase(mrbc_value *str);
int mrbc_string_downcase(mrbc_value *str);
int mrbc_string_utf8_size(const char *str);
int mrbc_string_utf8_char_len(const char *str, const char *end);
int mrbc_string_char_size(const char *str, int len);
int mrbc_string_chars2bytes(mrbc_value *src, int off, int idx);
int mrbc_string_bytes2chars(const mrbc_value *src, int byte_index);
//@endcond


/***** Inline functions *****************************************************/

//================================================================
/*! constructor by c string

  @param  vm	pointer to VM.
  @param  src	source string or NULL
  @return 	string object
*/
static inline mrbc_value mrbc_string_new_cstr(mrbc_vm *vm, const char *src)
{
  return mrbc_string_new(vm, src, (src ? strlen(src) : 0));
}


//================================================================
/*! compare
*/
static inline int mrbc_string_compare(const mrbc_value *v1, const mrbc_value *v2)
{
  int len = (v1->string->size < v2->string->size) ?
    v1->string->size : v2->string->size;

  int res = memcmp(v1->string->data, v2->string->data, len);
  if( res != 0 ) return res;

  return v1->string->size - v2->string->size;
}

//================================================================
/*! get size
*/
static inline int mrbc_string_size(const mrbc_value *str)
{
  return str->string->size;
}

//================================================================
/*! get c-language string (char *)
*/
static inline char * mrbc_string_cstr(const mrbc_value *v)
{
  return (char*)v->string->data;
}

//================================================================
/*! append c string (s1 += s2)

  @param  s1	pointer to target value 1
  @param  s2	pointer to char (c_str)
  @return	mrbc_error_code
*/
static inline int mrbc_string_append_cstr(mrbc_value *s1, const char *s2)
{
  return mrbc_string_append_cbuf( s1, s2, strlen(s2) );
}

#ifdef __cplusplus
}
#endif
#endif
