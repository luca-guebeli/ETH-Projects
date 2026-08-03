/**
  ******************************************************************************
  * @file    network.c
  * @author  AST Embedded Analytics Research Platform
  * @date    2026-05-28T14:56:04+0200
  * @brief   AI Tool Automatic Code Generator for Embedded NN computing
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  ******************************************************************************
  */

#include "ai_lite_inspect.h"
#include "ai_platform_interface.h"
#include "layers.h"
#include "core_convert.h"
#include "network.h"
#include "network_details.h"
#include "network_data.h"
#include "stai_events.h"

#include "lite_operators.h"

#include "ai_lite_inspect.h"
/*****************************************************************************/
#define STAI_INTERNAL_API_MAJOR               (1)
#define STAI_INTERNAL_API_MINOR               (0)
#define STAI_INTERNAL_API_MICRO               (0)

#define STAI_MAGIC                            (0xB1C00100)

/*****************************************************************************/
#define _STAI_CONCAT_ARG(a, b)     a ## b
#define STAI_CONCAT(a, b)         _STAI_CONCAT_ARG(a, b)

/*!  STAI_CAST SECTION                       *********************************/
#define STAI_CAST(type, expr) \
  ((type)(expr))


/*****************************************************************************/
#define STAI_SIZE(_size) \
  ((stai_size)(_size))

/*****************************************************************************/
#define STAI_INIT_BUFFER(_flags, _size, _address) \
  { \
    .size = (_size), \
    .address = (uintptr_t)(_address), \
    .flags = (_flags), \
  }

#define STAI_INIT_TENSOR(_name, _flags, _fmt, _size_bytes, _shape, _scale, _zeropoint) \
  { \
    .size_bytes = (_size_bytes), \
    .flags = (_flags), \
    .format = (stai_format)(_fmt), \
    .shape = STAI_PACK(_shape), \
    .scale = STAI_PACK(_scale), \
    .zeropoint = STAI_PACK(_zeropoint), \
    .name = (_name) \
  }

#define STAI_INIT_ARRAY(_size, _ptr) \
  { .size = STAI_SIZE(_size), .data = STAI_PACK(_ptr) }


#define STAI_CAST_ARRAY(_type, _size, _ptr) \
  { .size = STAI_SIZE(_size), .data = (_type)STAI_PACK(_ptr) }


#define STAI_DECLARE_ARRAY(_type, _size, ...) \
  { .size = STAI_SIZE(_size), .data = (_type[_size]) { STAI_PACK(__VA_ARGS__) } }


#define STAI_EMPTY_ARRAY() \
  { .size = 0, .data = NULL }


#define STAI_INIT_VERSION(_major, _minor, _micro) \
  { .major = (_major), .minor = (_minor), .micro = (_micro), .reserved = 0x0 }

/*****************************************************************************/
/**  Getters and setters  **/

#define STAI_GET_ARRAY_SIZE(nd_array) \
  (nd_array.size)


#define STAI_GET_ARRAY_ELEM(nd_array, pos) \
  (nd_array.data[(pos)])

#define _STAI_SET_ERROR(net_ctx, cond, value, exit) { \
  if (!(net_ctx)) { return STAI_ERROR_NETWORK_INVALID_CONTEXT_HANDLE; } \
  if (((uintptr_t)net_ctx) & (_STAI_CONTEXT_ALIGNMENT-1)) { return STAI_ERROR_NETWORK_INVALID_CONTEXT_ALIGNMENT; } \
  if (((value) >= STAI_ERROR_GENERIC) && (cond)) { \
    if ((net_ctx)->_return_code == STAI_SUCCESS) { \
      (net_ctx)->_return_code = (value); \
    } \
    return (exit); \
  } \
}

/*****************************************************************************/
/* TODO REMOVE THESE TWO MACROS */
#define STAI_EVENT_NODE_START_CB
#define STAI_EVENT_NODE_STOP_CB

#ifdef STAI_EVENT_NODE_START_CB
#ifndef _STAI_NETWORK_EVENT_NODE_START_CB
  #define _STAI_NETWORK_EVENT_NODE_START_CB(_node_id, _buffers_size, ...) \
  if (net_ctx->_callback) { \
    const stai_event_node_start_stop _start_event = { \
      .node_id=(_node_id), \
      .buffers={ \
        .size=(_buffers_size), \
        .data=(stai_ptr const*)(const stai_ptr[_buffers_size])STAI_PACK(__VA_ARGS__) \
      } \
    }; \
    net_ctx->_callback(net_ctx->_callback_cookie, STAI_EVENT_NODE_START, (const void*)&_start_event); \
  }
#endif
#else
  #define _STAI_NETWORK_EVENT_NODE_START_CB(_node_id, _buffers_size, ...) \
    do { /* _STAI_NETWORK_EVENT_NODE_START_CB() */ } while(0);
#endif      /* STAI_EVENT_NODE_START_CB */

#ifdef STAI_EVENT_NODE_STOP_CB
#ifndef _STAI_NETWORK_EVENT_NODE_STOP_CB
  #define _STAI_NETWORK_EVENT_NODE_STOP_CB(_node_id, _buffers_size, ...) \
  if (net_ctx->_callback) { \
    const stai_event_node_start_stop _stop_event = { \
      .node_id=(_node_id), \
      .buffers={ \
        .size=(_buffers_size), \
        .data=(stai_ptr const*)(stai_ptr[_buffers_size])STAI_PACK(__VA_ARGS__) \
      } \
    }; \
    net_ctx->_callback(net_ctx->_callback_cookie, STAI_EVENT_NODE_STOP, (const void*)&_stop_event); \
  }
#endif
#else
  #define _STAI_NETWORK_EVENT_NODE_STOP_CB(_node_id, _buffers_size, ...) \
    do { /* _STAI_NETWORK_EVENT_NODE_STOP_CB() */ } while(0);
#endif      /* STAI_EVENT_NODE_STOP_CB */


/*****************************************************************************/
#define _STAI_NETWORK_MODEL_SIGNATURE     "0xbedb1d4fa76415545fd386622914e250"
#define _STAI_NETWORK_DATETIME            "2026-05-28T14:56:04+0200"
#define _STAI_NETWORK_COMPILE_DATETIME    __DATE__ " " __TIME__

#define _STAI_CONTEXT_ALIGNMENT        STAI_NETWORK_CONTEXT_ALIGNMENT

/*****************************************************************************/
#define g_network_activations_1     (NULL)




#if defined(HAVE_NETWORK_INFO)
/*****************************************************************************/
static const stai_network_info g_network_info = {
  .model_signature = _STAI_NETWORK_MODEL_SIGNATURE,
  .c_compile_datetime = _STAI_NETWORK_COMPILE_DATETIME,
  .c_model_name = STAI_NETWORK_MODEL_NAME,
  .c_model_datetime = _STAI_NETWORK_DATETIME,
  .c_model_signature = 0x0,
  .runtime_version = STAI_INIT_VERSION(12, 0, 0),
  .tool_version = STAI_INIT_VERSION(4, 0, 0),
  .api_version = STAI_INIT_VERSION(1, 0, 0),
  .n_macc = STAI_NETWORK_MACC_NUM,
  .n_nodes = STAI_NETWORK_NODES_NUM,
  .flags = STAI_NETWORK_FLAGS,
  .n_inputs = STAI_NETWORK_IN_NUM,
  .n_outputs = STAI_NETWORK_OUT_NUM,
  .n_activations = STAI_NETWORK_ACTIVATIONS_NUM,
  .n_weights = STAI_NETWORK_WEIGHTS_NUM,
  .n_states = STAI_NETWORK_STATES_NUM,
  .inputs = (stai_tensor[STAI_NETWORK_IN_NUM]) {
    STAI_INIT_TENSOR(
      STAI_NETWORK_IN_1_NAME,
      STAI_NETWORK_IN_1_FLAGS,
      STAI_NETWORK_IN_1_FORMAT,
      STAI_NETWORK_IN_1_SIZE_BYTES,
      STAI_DECLARE_ARRAY(int32_t, 4, 1, 49, 40, 1),
      STAI_DECLARE_ARRAY(float, 1, 0.027451759204268456f),
      STAI_DECLARE_ARRAY(int16_t, 1, -14)),
    },
    .outputs = (stai_tensor[STAI_NETWORK_OUT_NUM]) {
    STAI_INIT_TENSOR(
      STAI_NETWORK_OUT_1_NAME,
      STAI_NETWORK_OUT_1_FLAGS,
      STAI_NETWORK_OUT_1_FORMAT,
      STAI_NETWORK_OUT_1_SIZE_BYTES,
      STAI_DECLARE_ARRAY(int32_t, 2, 1, 36),
      STAI_DECLARE_ARRAY(float, 1, 0.040261153131723404f),
      STAI_DECLARE_ARRAY(int16_t, 1, 22)),
    },
  .activations = (stai_tensor[STAI_NETWORK_ACTIVATIONS_NUM]) {
    STAI_INIT_TENSOR(
      (NULL),
      STAI_NETWORK_ACTIVATION_1_FLAGS,
      STAI_FORMAT_U8,
      STAI_NETWORK_ACTIVATION_1_SIZE_BYTES,
      STAI_DECLARE_ARRAY(int32_t, 1, 53604),
      STAI_EMPTY_ARRAY(),
      STAI_EMPTY_ARRAY()),
    },
  .weights = (stai_tensor[STAI_NETWORK_WEIGHTS_NUM]) {
    STAI_INIT_TENSOR(
      (NULL),
      STAI_NETWORK_WEIGHT_1_FLAGS,
      STAI_FORMAT_U8,
      STAI_NETWORK_WEIGHT_1_SIZE_BYTES,
      STAI_DECLARE_ARRAY(int32_t, 1, 613044),
      STAI_EMPTY_ARRAY(),
      STAI_EMPTY_ARRAY()),
    },

  .states = NULL
};
#endif

#define _STAI_CONTEXT_ACQUIRE(_net_ctx, _net_handle) \
  _stai_network_context* _net_ctx = (_stai_network_context*)(_net_handle); \
  STAI_ASSERT(_net_ctx != NULL) \
  _STAI_SET_ERROR(_net_ctx, _net_ctx->_magic != STAI_MAGIC, \
                  STAI_ERROR_NETWORK_INVALID_CONTEXT_HANDLE, _net_ctx->_return_code)


/*****************************************************************************/
static
void _stai_network_check(_stai_network_context* net_ctx)
{
  stai_size idx;

// Check activations status
  for (idx=0; idx<STAI_NETWORK_ACTIVATIONS_NUM; idx++) {
    if (net_ctx->_activations[idx] == NULL) break;
  }
  net_ctx->_flags |= (idx == STAI_NETWORK_ACTIVATIONS_NUM) ? STAI_FLAG_ACTIVATIONS : STAI_FLAG_NONE;
// Check inputs status
  for (idx=0; idx<STAI_NETWORK_IN_NUM; idx++) {
    if (net_ctx->_inputs[idx] == NULL) break;
  }
  net_ctx->_flags |= (idx == STAI_NETWORK_IN_NUM) ? STAI_FLAG_INPUTS : STAI_FLAG_NONE;

  // Check outputs status
  for (idx=0; idx<STAI_NETWORK_OUT_NUM; idx++) {
    if (net_ctx->_outputs[idx] == NULL) break;
  }
  net_ctx->_flags |= (idx == STAI_NETWORK_OUT_NUM) ? STAI_FLAG_OUTPUTS : STAI_FLAG_NONE;

// Check weights status
  for (idx=0; idx<STAI_NETWORK_WEIGHTS_NUM; idx++) {
    if (net_ctx->_weights[idx] == NULL) break;
  }
  net_ctx->_flags |= (idx == STAI_NETWORK_WEIGHTS_NUM) ? STAI_FLAG_WEIGHTS : STAI_FLAG_NONE;
STAI_PRINT("  [_stai_network_check] flags: 0x%08x\n", net_ctx->_flags)
}


/*****************************************************************************/
STAI_API_ENTRY
stai_return_code stai_network_init(
  stai_network* network)
{
  /* Memory where to store internal context is provided by applications as a raw byte buffer */
  _stai_network_context* net_ctx = (_stai_network_context*)(network);
  net_ctx->_return_code = STAI_SUCCESS;
  STAI_PRINT("[Entering Network Init] network(%p) context_size(%d)\n", net_ctx, (int32_t)sizeof(_stai_network_context))

  _STAI_SET_ERROR(net_ctx, STAI_NETWORK_CONTEXT_SIZE != sizeof(_stai_network_context),
                 STAI_ERROR_NETWORK_INVALID_CONTEXT_SIZE, net_ctx->_return_code)

  {
    const _stai_network_context _network_context = {
      ._magic = STAI_MAGIC,
      ._signature = STAI_NETWORK_MODEL_SIGNATURE,
      ._flags = STAI_NETWORK_FLAGS,
      ._return_code = STAI_SUCCESS,
      ._callback = NULL,
      ._callback_cookie = NULL,
      ._activations = {
      (stai_ptr)g_network_activations_1
      },
      ._weights = {
      (stai_ptr)g_network_weights_array
      },
      ._inputs = {
    NULL},
      ._outputs = {
    NULL},
    };

    // Deep copy of internal context to opaque buffer provided by app
    *net_ctx = _network_context;

    _stai_network_check(net_ctx);
  }

  return net_ctx->_return_code;
}


STAI_API_ENTRY
stai_return_code stai_network_deinit(
  stai_network* network)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)

  /*  Reset flags to initial state  */
  net_ctx->_flags = STAI_NETWORK_FLAGS;
  return net_ctx->_return_code;
}

/*****************************************************************************/



/* Int quant #0 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(conv2d_8_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.0348631925880909f),
    AI_PACK_INTQ_ZP(-128)))

/* Int quant #1 */
AI_INTQ_INFO_LIST_OBJ_DECLARE(pool_9_output_array_intq, AI_STATIC,
  AI_BUFFER_META_FLAG_SCALE_FLOAT|AI_BUFFER_META_FLAG_ZEROPOINT_S8, 1,
  AI_PACK_INTQ_INFO(
    AI_PACK_INTQ_SCALE(0.002285665599629283f),
    AI_PACK_INTQ_ZP(-128)))



/* Array#0 */
AI_ARRAY_OBJ_DECLARE(
  conv2d_8_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 5040, AI_STATIC)

/* Array#1 */
AI_ARRAY_OBJ_DECLARE(
  pool_9_output_array, AI_ARRAY_FORMAT_S8,
  NULL, NULL, 144, AI_STATIC)



/* Tensor #0 */
AI_TENSOR_OBJ_DECLARE(
  conv2d_8_output, AI_STATIC,
  40, 0x1,
  AI_SHAPE_INIT(4, 1, 144, 5, 7), AI_STRIDE_INIT(4, 1, 1, 144, 720),
  1, &conv2d_8_output_array, &conv2d_8_output_array_intq)

/* Tensor #1 */
AI_TENSOR_OBJ_DECLARE(
  pool_9_output, AI_STATIC,
  47, 0x1,
  AI_SHAPE_INIT(4, 1, 144, 1, 1), AI_STRIDE_INIT(4, 1, 1, 144, 144),
  1, &pool_9_output_array, &pool_9_output_array_intq)


AI_TENSOR_CHAIN_OBJ_DECLARE(
  pool_9_chain, AI_STATIC_CONST, 4,
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &conv2d_8_output),
  AI_TENSOR_LIST_OBJ_INIT(AI_FLAG_NONE, 1, &pool_9_output),
  AI_TENSOR_LIST_OBJ_EMPTY,
  AI_TENSOR_LIST_OBJ_EMPTY
)

AI_LAYER_OBJ_DECLARE(
  pool_9_layer, 9,
  POOL_TYPE, 0x0, NULL,
  pool, forward_ap_integer_INT8,
  &pool_9_chain,
  NULL, &pool_9_layer, AI_STATIC, 
  .pool_size = AI_SHAPE_2D_INIT(5, 7), 
  .pool_stride = AI_SHAPE_2D_INIT(5, 7), 
  .pool_pad = AI_SHAPE_INIT(4, 0, 0, 0, 0), 
)
/**  Hybrid layers declarations section  *************************************/
void forward_lite_ap_integer_INT8_pool_9(_stai_network_context* net_ctx)
{
  conv2d_8_output_array.data = AI_PTR(net_ctx->_activations[0] + 5184);
  conv2d_8_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 5184);
  pool_9_output_array.data = AI_PTR(net_ctx->_activations[0] + 10224);
  pool_9_output_array.data_start = AI_PTR(net_ctx->_activations[0] + 10224);
  _STAI_NETWORK_EVENT_NODE_START_CB(9, 1, { conv2d_8_output.data->data});
  forward_ap_integer_INT8(&pool_9_layer);
  _STAI_NETWORK_EVENT_NODE_STOP_CB(9, 1, { pool_9_output.data->data});
}

/*****************************************************************************/


static const ai_u16 conv2d_0_t_in_0_shape_w_const_u16 = 40;
static const ai_u16 conv2d_0_t_in_0_shape_h_const_u16 = 49;
static const ai_u16 conv2d_0_t_in_0_shape_ch_const_u16 = 1;
static const ai_u16 conv2d_0_t_out_0_shape_ch_const_u16 = 36;
static const ai_u16 conv2d_0_t_weight_0_shape_w_const_u16 = 3;
static const ai_u16 conv2d_0_t_weight_0_shape_h_const_u16 = 3;
static const ai_u16 conv2d_0_l_stride_1_const_u16 = 2;
static const ai_u16 conv2d_0_l_stride_0_const_u16 = 1;
static const ai_i32 conv2d_0_l_pad_W_0_const_s32 = 0;
static const ai_i32 conv2d_0_l_pad_H_0_const_s32 = 1;
static const ai_i8 conv2d_0_t_in_0_fmt_zero_const_s8 = -14;
static const ai_i8 conv2d_0_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_0_t_in_0_fmt_scale_const_f32 = 0.027451759204268456f;
static const ai_float conv2d_0_t_out_0_fmt_scale_const_f32 = 0.08010473102331161f;
static const ai_float conv2d_0_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.006549874786287546f, 0.0071113817393779755f, 0.013697749935090542f, 0.019217971712350845f, 0.016863306984305382f, 0.008612188510596752f, 0.0034961674828082323f, 0.00854179821908474f, 0.027481812983751297f, 0.008216654881834984f, 0.0026356540620326996f, 0.0044861757196486f, 0.010421594604849815f, 0.003144180867820978f, 0.010278748348355293f, 0.0040790000930428505f, 0.020768197253346443f, 0.0036925890017300844f, 0.003472730750218034f, 0.015559051185846329f, 0.006371456664055586f, 0.020154183730483055f, 0.029177941381931305f, 0.00878196395933628f, 0.012303343042731285f, 0.021749453619122505f, 0.013094000518321991f, 0.010403326712548733f, 0.009970350190997124f, 0.017108790576457977f, 0.001399913220666349f, 0.009492621757090092f, 0.004278677515685558f, 0.006569652818143368f, 0.005183071363717318f, 0.008802243508398533f);
static const ai_layer_format_type conv2d_0_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;
static const ai_u16 conv2d_0_t_out_0_shape_w_const_u16 = 20;
static const ai_u16 conv2d_0_t_out_0_shape_h_const_u16 = 49;

static const ai_i8 conv2d_1_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_1_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_1_pad_before_t_in_0_shape_h_const_u32 = 49;

static const ai_u16 conv2d_1_t_in_0_shape_w_const_u16 = 22;
static const ai_u16 conv2d_1_t_in_0_shape_h_const_u16 = 51;
static const ai_u16 conv2d_1_t_in_0_shape_ch_const_u16 = 36;
static const ai_u16 conv2d_1_t_out_0_shape_ch_const_u16 = 36;
static const ai_i8 conv2d_1_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_1_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_1_t_in_0_fmt_scale_const_f32 = 0.08010473102331161f;
static const ai_float conv2d_1_t_out_0_fmt_scale_const_f32 = 0.06679786741733551f;
static const ai_float conv2d_1_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0011257844744250178f, 0.001096281106583774f, 0.0011836769990622997f, 0.0012655403697863221f, 0.0012017088010907173f, 0.000916078919544816f, 0.0008731659036129713f, 0.0011794593883678317f, 0.0016799586592242122f, 0.0010963217355310917f, 0.0012159213656559587f, 0.000904030806850642f, 0.0010426907101646066f, 0.0006389386835508049f, 0.0008109692134894431f, 0.001305001205764711f, 0.0008340776548720896f, 0.0009193233563564718f, 0.001501192688010633f, 0.0007072932785376906f, 0.0011736387386918068f, 0.0013466611271724105f, 0.0006364774890244007f, 0.002060138853266835f, 0.0009300477686338127f, 0.0014349875273182988f, 0.0011566535104066133f, 0.0012188112596049905f, 0.0013487784890457988f, 0.0012664690148085356f, 0.0008041776018217206f, 0.0010750906076282263f, 0.0013983872486278415f, 0.0011532781645655632f, 0.0009874097304418683f, 0.0015331614995375276f);
static const ai_layer_format_type conv2d_1_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;
static const ai_u16 conv2d_1_t_out_0_shape_w_const_u16 = 20;
static const ai_u16 conv2d_1_t_out_0_shape_h_const_u16 = 49;

static const ai_i8 conv2d_2_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_2_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_2_pad_before_t_in_0_shape_h_const_u32 = 49;

static const ai_u16 conv2d_2_t_in_0_shape_w_const_u16 = 22;
static const ai_u16 conv2d_2_t_in_0_shape_h_const_u16 = 51;
static const ai_u16 conv2d_2_t_in_0_shape_ch_const_u16 = 36;
static const ai_u16 conv2d_2_t_out_0_shape_ch_const_u16 = 72;
static const ai_u16 conv2d_2_t_weight_0_shape_w_const_u16 = 3;
static const ai_u16 conv2d_2_t_weight_0_shape_h_const_u16 = 3;
static const ai_u16 conv2d_2_l_stride_1_const_u16 = 2;
static const ai_u16 conv2d_2_l_stride_0_const_u16 = 2;
static const ai_i8 conv2d_2_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_2_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_2_t_in_0_fmt_scale_const_f32 = 0.06679786741733551f;
static const ai_float conv2d_2_t_out_0_fmt_scale_const_f32 = 0.058193229138851166f;
static const ai_float conv2d_2_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0015526695642620325f, 0.001107722637243569f, 0.0017738415626809f, 0.001320190611295402f, 0.0013335187686607242f, 0.0015715369954705238f, 0.00152579543646425f, 0.0017506139120087028f, 0.002091679722070694f, 0.0017336762975901365f, 0.0014106000307947397f, 0.0012709760339930654f, 0.0019480693154036999f, 0.0013423978816717863f, 0.0023210232611745596f, 0.0018188182730227709f, 0.00248713418841362f, 0.0018271273002028465f, 0.0011654143454506993f, 0.001473432406783104f, 0.0017643410246819258f, 0.0012124759377911687f, 0.0014901761896908283f, 0.0014722645282745361f, 0.0011855033226311207f, 0.0016405433416366577f, 0.0014193494571372867f, 0.0014992220094427466f, 0.0014844713732600212f, 0.0014991705538704991f, 0.0023091600742191076f, 0.0017501290421932936f, 0.0014016467612236738f, 0.001319154049269855f, 0.0013518895721063018f, 0.0013670852640643716f, 0.001482635852880776f, 0.0015905216569080949f, 0.0017989102052524686f, 0.001449953531846404f, 0.0015798516105860472f, 0.0018211205024272203f, 0.0014640090521425009f, 0.001461234176531434f, 0.0014587643090635538f, 0.001389200915582478f, 0.0013853550190106034f, 0.0015467437915503979f, 0.0022542844526469707f, 0.0021675778552889824f, 0.001590440166182816f, 0.0021880280692130327f, 0.0017802868969738483f, 0.0013582598185166717f, 0.001646722899749875f, 0.0019012863049283624f, 0.0018259144853800535f, 0.0016299751587212086f, 0.0018696804763749242f, 0.0018471936928108335f, 0.0018864063313230872f, 0.0016180513193830848f, 0.0015541411703452468f, 0.0016386937350034714f, 0.0020807310938835144f, 0.001243072678335011f, 0.0013308082707226276f, 0.0015071993693709373f, 0.0013056856114417315f, 0.001643589697778225f, 0.0017257720464840531f, 0.0016121786320582032f);
static const ai_layer_format_type conv2d_2_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;
static const ai_u16 conv2d_2_t_out_0_shape_w_const_u16 = 10;
static const ai_u16 conv2d_2_t_out_0_shape_h_const_u16 = 25;

static const ai_i8 conv2d_3_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_3_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_3_pad_before_t_in_0_shape_h_const_u32 = 25;

static const ai_u16 conv2d_3_t_in_0_shape_w_const_u16 = 12;
static const ai_u16 conv2d_3_t_in_0_shape_h_const_u16 = 27;
static const ai_u16 conv2d_3_t_in_0_shape_ch_const_u16 = 72;
static const ai_u16 conv2d_3_t_out_0_shape_ch_const_u16 = 72;
static const ai_i8 conv2d_3_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_3_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_3_t_in_0_fmt_scale_const_f32 = 0.058193229138851166f;
static const ai_float conv2d_3_t_out_0_fmt_scale_const_f32 = 0.029511786997318268f;
static const ai_float conv2d_3_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0012252617161720991f, 0.0013482158537954092f, 0.0015025240136310458f, 0.0018729034345597029f, 0.001965581439435482f, 0.0012563441414386034f, 0.001796634984202683f, 0.0012894227402284741f, 0.0013751039514318109f, 0.001248653861694038f, 0.0015495745465159416f, 0.0014861184172332287f, 0.0013587391003966331f, 0.0012640292989090085f, 0.001634575892239809f, 0.0015024258755147457f, 0.0011538626858964562f, 0.0012128946837037802f, 0.0015143627533689141f, 0.0015398806426674128f, 0.0013213326456025243f, 0.0010984812397509813f, 0.0020186787005513906f, 0.0012300952803343534f, 0.0013586016139015555f, 0.001144104520790279f, 0.0012913395185023546f, 0.001374176237732172f, 0.001440353225916624f, 0.0016375244595110416f, 0.00114289834164083f, 0.0014618223067373037f, 0.0014057556400075555f, 0.0017490510363131762f, 0.0013405380304902792f, 0.0012771663023158908f, 0.0014218216529116035f, 0.0015726367710158229f, 0.0014629673678427935f, 0.0014236925635486841f, 0.001160771818831563f, 0.0011643851175904274f, 0.0011512335622683167f, 0.0016909117111936212f, 0.001561079639941454f, 0.0013163249241188169f, 0.0015386793529614806f, 0.001247745705768466f, 0.0012923816684633493f, 0.001161854132078588f, 0.0016079217894002795f, 0.0016475238371640444f, 0.001292628119699657f, 0.0014601601287722588f, 0.0010172748006880283f, 0.001311766798608005f, 0.0011695553548634052f, 0.0012596509186550975f, 0.0011982510332018137f, 0.0012493616668507457f, 0.0012177821481600404f, 0.0015554591082036495f, 0.0011471437755972147f, 0.0010437164455652237f, 0.0011960800038650632f, 0.0016735875979065895f, 0.0017859464278444648f, 0.0015066997148096561f, 0.0014599820133298635f, 0.0011922934791073203f, 0.001221159240230918f, 0.0015781351830810308f);
static const ai_layer_format_type conv2d_3_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;
static const ai_u16 conv2d_3_t_out_0_shape_w_const_u16 = 10;
static const ai_u16 conv2d_3_t_out_0_shape_h_const_u16 = 25;

static const ai_i8 conv2d_4_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_4_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_4_pad_before_t_in_0_shape_h_const_u32 = 25;

static const ai_u16 conv2d_4_t_in_0_shape_w_const_u16 = 12;
static const ai_u16 conv2d_4_t_in_0_shape_h_const_u16 = 27;
static const ai_u16 conv2d_4_t_in_0_shape_ch_const_u16 = 72;
static const ai_u16 conv2d_4_t_out_0_shape_ch_const_u16 = 108;
static const ai_u16 conv2d_4_t_weight_0_shape_w_const_u16 = 3;
static const ai_u16 conv2d_4_t_weight_0_shape_h_const_u16 = 3;
static const ai_u16 conv2d_4_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_4_l_stride_0_const_u16 = 2;
static const ai_i8 conv2d_4_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_4_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_4_t_in_0_fmt_scale_const_f32 = 0.029511786997318268f;
static const ai_float conv2d_4_t_out_0_fmt_scale_const_f32 = 0.0264121200889349f;
static const ai_float conv2d_4_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0015428788028657436f, 0.0017740564653649926f, 0.0016689194599166512f, 0.001840043580159545f, 0.0014192058006301522f, 0.0015582408523187041f, 0.0016378324944525957f, 0.0016511846333742142f, 0.0018572243861854076f, 0.0015981107717379928f, 0.0016215346986427903f, 0.0017370166024193168f, 0.0015162075869739056f, 0.0011687964433804154f, 0.0019159535877406597f, 0.0016907625831663609f, 0.0015634470619261265f, 0.001688085263594985f, 0.0015631348360329866f, 0.0017736211884766817f, 0.0015343063278123736f, 0.002242370741441846f, 0.0013492023572325706f, 0.0014284563949331641f, 0.0013667732710018754f, 0.0018470061477273703f, 0.0018192044226452708f, 0.0017155283130705357f, 0.0022053697612136602f, 0.0019267164170742035f, 0.0017171127256006002f, 0.0017508685123175383f, 0.0017848116112872958f, 0.0016188268782570958f, 0.0014217877760529518f, 0.0015345084248110652f, 0.0014664141926914454f, 0.0015733051113784313f, 0.0015575180295854807f, 0.0020186500623822212f, 0.0016529402928426862f, 0.0012226331746205688f, 0.0017295522848144174f, 0.0016964871902018785f, 0.0013763620518147945f, 0.0016589509323239326f, 0.0019375765696167946f, 0.001551251858472824f, 0.0022963499650359154f, 0.0017997061368077993f, 0.001504735555499792f, 0.0016946446849033237f, 0.0013293935917317867f, 0.0015910508809611201f, 0.001364432624541223f, 0.0019493510480970144f, 0.0019107320113107562f, 0.0014684188645333052f, 0.0015481754671782255f, 0.001676624407991767f, 0.0017456767382100224f, 0.0014923624694347382f, 0.001618184964172542f, 0.0015202411450445652f, 0.0015028511406853795f, 0.0014905601274222136f, 0.0015936576528474689f, 0.0015126552898436785f, 0.0015457107219845057f, 0.0017351580318063498f, 0.0015670274151489139f, 0.0015151150291785598f, 0.0012648230185732245f, 0.0013890373520553112f, 0.0013249501353129745f, 0.0015683163655921817f, 0.0016740526771172881f, 0.001605998957529664f, 0.0017654101829975843f, 0.001313157961703837f, 0.0014509204775094986f, 0.0016890786355361342f, 0.0016142659587785602f, 0.0015043825842440128f, 0.0017110059270635247f, 0.001714316662400961f, 0.0017083485145121813f, 0.0019301720894873142f, 0.0018461350118741393f, 0.001909220707602799f, 0.0015140038449317217f, 0.001892794854938984f, 0.0015897505218163133f, 0.001312533626332879f, 0.0018192005809396505f, 0.0014676394639536738f, 0.0016467970563098788f, 0.0014745162334293127f, 0.001646688673645258f, 0.0018803814891725779f, 0.0014762966893613338f, 0.0014574597589671612f, 0.0019113546004518867f, 0.002137340372428298f, 0.0014811260625720024f, 0.0015121068572625518f, 0.0019931679125875235f, 0.0016085938550531864f);
static const ai_layer_format_type conv2d_4_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;
static const ai_u16 conv2d_4_t_out_0_shape_w_const_u16 = 10;
static const ai_u16 conv2d_4_t_out_0_shape_h_const_u16 = 13;

static const ai_i8 conv2d_5_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_5_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_5_pad_before_t_in_0_shape_h_const_u32 = 13;

static const ai_u16 conv2d_5_t_in_0_shape_w_const_u16 = 12;
static const ai_u16 conv2d_5_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_5_t_in_0_shape_ch_const_u16 = 108;
static const ai_u16 conv2d_5_t_out_0_shape_ch_const_u16 = 108;
static const ai_i8 conv2d_5_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_5_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_5_t_in_0_fmt_scale_const_f32 = 0.0264121200889349f;
static const ai_float conv2d_5_t_out_0_fmt_scale_const_f32 = 0.022678591310977936f;
static const ai_float conv2d_5_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0014114001533016562f, 0.0018385689472779632f, 0.0017606006003916264f, 0.0014563938602805138f, 0.0012357259402051568f, 0.0015602260828018188f, 0.0015782626578584313f, 0.0012692696182057261f, 0.0013689424376934767f, 0.0014884119154885411f, 0.0011519211111590266f, 0.0017203532624989748f, 0.0015752575127407908f, 0.0013900984777137637f, 0.0012265226105228066f, 0.0020720865577459335f, 0.0018405549926683307f, 0.0013670875923708081f, 0.0012030638754367828f, 0.0015600642655044794f, 0.0013163723051548004f, 0.0021176866721361876f, 0.0017572982469573617f, 0.0019822625909000635f, 0.001309612300246954f, 0.0016289451159536839f, 0.0017919500824064016f, 0.0014914851635694504f, 0.001639154157601297f, 0.0018335424829274416f, 0.0013446996454149485f, 0.0013789008371531963f, 0.0015250355936586857f, 0.001867505838163197f, 0.002059891587123275f, 0.0018279089126735926f, 0.0012799391988664865f, 0.0015211945865303278f, 0.001701200962997973f, 0.0014167824992910028f, 0.0017198764253407717f, 0.0011823853710666299f, 0.0021200331393629313f, 0.0012906547635793686f, 0.002280288841575384f, 0.001816176692955196f, 0.0014857393689453602f, 0.0015595367876812816f, 0.001379758003167808f, 0.0013352810638025403f, 0.001681172987446189f, 0.0011797279585152864f, 0.001542048528790474f, 0.0015783378621563315f, 0.0012984566856175661f, 0.0017875217599794269f, 0.0015849919291213155f, 0.0012462290469557047f, 0.0015639704652130604f, 0.001574093010276556f, 0.0010420557809993625f, 0.0014831222360953689f, 0.0019822195172309875f, 0.0015640200581401587f, 0.0014511221088469028f, 0.0018818593816831708f, 0.0013558147475123405f, 0.0013406488578766584f, 0.0013331645168364048f, 0.002327264053747058f, 0.0016667735762894154f, 0.0013960656942799687f, 0.0015268211718648672f, 0.0014710963005200028f, 0.0014303849311545491f, 0.0016875035362318158f, 0.0014357579639181495f, 0.0013604093110188842f, 0.0013661565026268363f, 0.001674627186730504f, 0.0015094325644895434f, 0.0015689845895394683f, 0.001625220524147153f, 0.0015464182943105698f, 0.001742085674777627f, 0.001705516828224063f, 0.0013108514249324799f, 0.0011841119267046452f, 0.0013229212490841746f, 0.0012292973697185516f, 0.002035735873505473f, 0.001346409204415977f, 0.0013907881220802665f, 0.0016406512586399913f, 0.0013838717713952065f, 0.0015250926371663809f, 0.0016714812954887748f, 0.00145633309148252f, 0.0015867282636463642f, 0.0019968480337411165f, 0.0014399326173588634f, 0.0014371833531185985f, 0.0016949563287198544f, 0.001692022429779172f, 0.001352113438770175f, 0.001371053047478199f, 0.0017426654230803251f, 0.001212832285091281f);
static const ai_layer_format_type conv2d_5_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;
static const ai_u16 conv2d_5_t_out_0_shape_w_const_u16 = 10;
static const ai_u16 conv2d_5_t_out_0_shape_h_const_u16 = 13;

static const ai_i8 conv2d_6_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_6_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_6_pad_before_t_in_0_shape_h_const_u32 = 13;

static const ai_u16 conv2d_6_t_in_0_shape_w_const_u16 = 12;
static const ai_u16 conv2d_6_t_in_0_shape_h_const_u16 = 15;
static const ai_u16 conv2d_6_t_in_0_shape_ch_const_u16 = 108;
static const ai_u16 conv2d_6_t_out_0_shape_ch_const_u16 = 144;
static const ai_u16 conv2d_6_t_weight_0_shape_w_const_u16 = 3;
static const ai_u16 conv2d_6_t_weight_0_shape_h_const_u16 = 3;
static const ai_u16 conv2d_6_l_stride_1_const_u16 = 2;
static const ai_u16 conv2d_6_l_stride_0_const_u16 = 2;
static const ai_i8 conv2d_6_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_6_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_6_t_in_0_fmt_scale_const_f32 = 0.022678591310977936f;
static const ai_float conv2d_6_t_out_0_fmt_scale_const_f32 = 0.03003980591893196f;
static const ai_float conv2d_6_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.002064879983663559f, 0.001686561037786305f, 0.0016282001743093133f, 0.0012630736455321312f, 0.002009812043979764f, 0.0017115992959588766f, 0.0017953327624127269f, 0.002377214143052697f, 0.0013375453418120742f, 0.0024833925999701023f, 0.002114909701049328f, 0.0018476711120456457f, 0.0016204052371904254f, 0.0010914619779214263f, 0.0013572577154263854f, 0.001564863952808082f, 0.0013607130385935307f, 0.0013115619076415896f, 0.0012918857391923666f, 0.0015861077699810266f, 0.0014610743382945657f, 0.001988399075344205f, 0.001762673375196755f, 0.0014601383591070771f, 0.0009736139909364283f, 0.0018117446452379227f, 0.0015586101217195392f, 0.0023201366420835257f, 0.0011906176805496216f, 0.0011930842883884907f, 0.001305255456827581f, 0.003496506717056036f, 0.0018040529685094953f, 0.0018239812925457954f, 0.0017588601913303137f, 0.0013851927360519767f, 0.002483759541064501f, 0.001306105055846274f, 0.001738626742735505f, 0.0028384439647197723f, 0.0022030009422451258f, 0.0026560495607554913f, 0.00268148398026824f, 0.0034557299222797155f, 0.0020656322594732046f, 0.004189908038824797f, 0.0010629853932186961f, 0.002591216005384922f, 0.0029146000742912292f, 0.003924417309463024f, 0.0021354281343519688f, 0.0019346289336681366f, 0.0021289854776114225f, 0.0025682977866381407f, 0.002208197023719549f, 0.00229137996211648f, 0.0015159966424107552f, 0.0015905261971056461f, 0.003612858010455966f, 0.0015732980100437999f, 0.0017233975231647491f, 0.0018147240625694394f, 0.0016323274467140436f, 0.0024166072253137827f, 0.002585400827229023f, 0.0016661863774061203f, 0.0025813188403844833f, 0.00199041236191988f, 0.001609911909326911f, 0.0012865127064287663f, 0.001884616445749998f, 0.002168886596336961f, 0.0035810768604278564f, 0.0023232754319906235f, 0.002033473690971732f, 0.004300928208976984f, 0.0015019677812233567f, 0.0024907507468014956f, 0.002175110625103116f, 0.001891584717668593f, 0.0015631502028554678f, 0.002176417736336589f, 0.002068987814709544f, 0.0015244254609569907f, 0.0021122395992279053f, 0.001214194344356656f, 0.0021309303119778633f, 0.001930616912432015f, 0.001494031515903771f, 0.0013258068356662989f, 0.0015784230781719089f, 0.0019382309401407838f, 0.002150527900084853f, 0.0027116197161376476f, 0.001995556987822056f, 0.001613335800357163f, 0.0008338035549968481f, 0.002281032269820571f, 0.0028047917876392603f, 0.0022842560429126024f, 0.0008942465065047145f, 0.001791441347450018f, 0.002027495764195919f, 0.0015370126347988844f, 0.0012605645461007953f, 0.002445776481181383f, 0.0020204908214509487f, 0.001533052185550332f, 0.0012730190064758062f, 0.0019050838891416788f, 0.0014956947416067123f, 0.0013383511686697602f, 0.0018061897717416286f, 0.0019006924703717232f, 0.0019618708174675703f, 0.002092985901981592f, 0.0026036836206912994f, 0.002002943307161331f, 0.00161095114890486f, 0.0024788458831608295f, 0.002029018709436059f, 0.0011604876490309834f, 0.003615225199609995f, 0.0018949523800984025f, 0.002421710640192032f, 0.002543983981013298f, 0.0019174591870978475f, 0.0018213812727481127f, 0.0017170256469398737f, 0.002122909761965275f, 0.0013829744420945644f, 0.0015796690713614225f, 0.002771167317405343f, 0.0016127415001392365f, 0.0015207941178232431f, 0.001590728759765625f, 0.0013006338849663734f, 0.002097733085975051f, 0.0012000110000371933f, 0.0014168310444802046f, 0.003533510724082589f, 0.001709149917587638f, 0.0019288478652015328f, 0.0026885925326496363f);
static const ai_layer_format_type conv2d_6_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;
static const ai_u16 conv2d_6_t_out_0_shape_w_const_u16 = 5;
static const ai_u16 conv2d_6_t_out_0_shape_h_const_u16 = 7;

static const ai_i8 conv2d_7_pad_before_v_pad_constant_value_const_s8[] = LITE_ARRAY_VALUES(-128);
static const ai_i16 conv2d_7_pad_before_t_in_0_fmt_bitsize_const_s16 = 8;
static const ai_u32 conv2d_7_pad_before_t_in_0_shape_h_const_u32 = 7;

static const ai_u16 conv2d_7_t_in_0_shape_w_const_u16 = 7;
static const ai_u16 conv2d_7_t_in_0_shape_h_const_u16 = 9;
static const ai_u16 conv2d_7_t_in_0_shape_ch_const_u16 = 144;
static const ai_u16 conv2d_7_t_out_0_shape_ch_const_u16 = 144;
static const ai_i8 conv2d_7_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_7_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_7_t_in_0_fmt_scale_const_f32 = 0.03003980591893196f;
static const ai_float conv2d_7_t_out_0_fmt_scale_const_f32 = 0.031219925731420517f;
static const ai_float conv2d_7_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.0034248551819473505f, 0.0025123595260083675f, 0.003965757321566343f, 0.003576411632820964f, 0.0037816257681697607f, 0.0025249149184674025f, 0.0027851995546370745f, 0.0031942720524966717f, 0.001986228860914707f, 0.0020431389566510916f, 0.003865326289087534f, 0.0026380696799606085f, 0.0026434448082000017f, 0.0036385778803378344f, 0.0029589671175926924f, 0.002814070787280798f, 0.00318319839425385f, 0.0023577469401061535f, 0.002985295606777072f, 0.003191340481862426f, 0.002454724395647645f, 0.00278800749219954f, 0.0036361352540552616f, 0.002863488858565688f, 0.0029181947465986013f, 0.003296314738690853f, 0.002609491581097245f, 0.0032822752837091684f, 0.002008014125749469f, 0.003049745224416256f, 0.0029344428330659866f, 0.0035341933835297823f, 0.0035697980783879757f, 0.006477439776062965f, 0.0029872863087803125f, 0.0026541929692029953f, 0.0022098515182733536f, 0.0020520794205367565f, 0.0027210593689233065f, 0.0029467856511473656f, 0.003304954618215561f, 0.002270589116960764f, 0.0024152863770723343f, 0.0026773083955049515f, 0.00190208840649575f, 0.0023904547560960054f, 0.00309114926494658f, 0.005691316910088062f, 0.0036228687968105078f, 0.004287521354854107f, 0.0025586176197975874f, 0.005358004476875067f, 0.002392824972048402f, 0.002291546668857336f, 0.003542224643751979f, 0.0019803191535174847f, 0.0024627598468214273f, 0.0016854378627613187f, 0.002560876775532961f, 0.0027528677601367235f, 0.0022444454953074455f, 0.0035035223700106144f, 0.0025477828457951546f, 0.002448077779263258f, 0.0036073382943868637f, 0.002674645045772195f, 0.001791122485883534f, 0.0030062715522944927f, 0.002479664282873273f, 0.002065178006887436f, 0.0036558781284838915f, 0.005172952078282833f, 0.0017723216442391276f, 0.0038740504533052444f, 0.003707245923578739f, 0.0033522399608045816f, 0.003191206604242325f, 0.0033506702166050673f, 0.0030945055186748505f, 0.003819539677351713f, 0.004175534471869469f, 0.0021683359518647194f, 0.002259029308333993f, 0.007119894027709961f, 0.0035763552878051996f, 0.0024392912164330482f, 0.003619367955252528f, 0.003352390369400382f, 0.002814199775457382f, 0.0039024276193231344f, 0.003484004409983754f, 0.002394905313849449f, 0.003397183958441019f, 0.006045237183570862f, 0.0028104784432798624f, 0.003525614272803068f, 0.004615236539393663f, 0.002147303195670247f, 0.002512893872335553f, 0.003427851479500532f, 0.0029308206867426634f, 0.0022953602019697428f, 0.0059330640360713005f, 0.0049048918299376965f, 0.005299725569784641f, 0.002555143553763628f, 0.0036821402609348297f, 0.0036134764086455107f, 0.004136496223509312f, 0.0030879152473062277f, 0.0021084952168166637f, 0.0026662747841328382f, 0.0038953896146267653f, 0.005039552692323923f, 0.0034035679418593645f, 0.0025078842882066965f, 0.0027415871154516935f, 0.0032087434083223343f, 0.0023902677930891514f, 0.003121272660791874f, 0.0030187044758349657f, 0.002096631098538637f, 0.003143289824947715f, 0.003759422805160284f, 0.0023308477830141783f, 0.0037779645062983036f, 0.002569100819528103f, 0.002202024217694998f, 0.0033992130775004625f, 0.002108200453221798f, 0.0021879866253584623f, 0.004442398436367512f, 0.002797202905640006f, 0.003376841777935624f, 0.002884437097236514f, 0.00216866796836257f, 0.0028104688972234726f, 0.003675272222608328f, 0.0025416396092623472f, 0.0022614665795117617f, 0.002848089439794421f, 0.0027315441984683275f, 0.0035158905666321516f, 0.004159911070019007f);
static const ai_layer_format_type conv2d_7_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;
static const ai_u16 conv2d_7_t_out_0_shape_w_const_u16 = 5;
static const ai_u16 conv2d_7_t_out_0_shape_h_const_u16 = 7;

static const ai_u16 conv2d_8_t_in_0_shape_w_const_u16 = 5;
static const ai_u16 conv2d_8_t_in_0_shape_h_const_u16 = 7;
static const ai_u16 conv2d_8_l_stride_1_const_u16 = 1;
static const ai_u16 conv2d_8_l_stride_0_const_u16 = 1;
static const ai_u16 conv2d_8_t_in_0_shape_ch_const_u16 = 144;
static const ai_u16 conv2d_8_t_out_0_shape_ch_const_u16 = 144;
static const ai_i8 conv2d_8_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 conv2d_8_t_out_0_fmt_zero_const_s8 = -128;
static const ai_float conv2d_8_t_in_0_fmt_scale_const_f32 = 0.031219925731420517f;
static const ai_float conv2d_8_t_out_0_fmt_scale_const_f32 = 0.0348631925880909f;
static const ai_float conv2d_8_t_weight_0_fmt_scale_const_f32[] = LITE_ARRAY_VALUES(0.014072544872760773f, 0.011046342551708221f, 0.013487732037901878f, 0.013189662247896194f, 0.012266132049262524f, 0.013758406043052673f, 0.01241610012948513f, 0.011198998428881168f, 0.016546133905649185f, 0.011568826623260975f, 0.010786084458231926f, 0.012190022505819798f, 0.010932776145637035f, 0.015273922123014927f, 0.014625762589275837f, 0.014409711584448814f, 0.011936102993786335f, 0.010824667289853096f, 0.012317663989961147f, 0.013325304724276066f, 0.011586225591599941f, 0.012595157139003277f, 0.011220683343708515f, 0.015015020966529846f, 0.016002725809812546f, 0.011394836939871311f, 0.012602356262505054f, 0.011999673210084438f, 0.013641654513776302f, 0.0132672730833292f, 0.012960156425833702f, 0.011580589227378368f, 0.012599393725395203f, 0.012697968631982803f, 0.01232331432402134f, 0.011290124617516994f, 0.01023308839648962f, 0.013507877476513386f, 0.011453144252300262f, 0.011835403740406036f, 0.012556678615510464f, 0.010438956320285797f, 0.016719099134206772f, 0.011779245920479298f, 0.011324174702167511f, 0.011293765157461166f, 0.010593999177217484f, 0.014956559054553509f, 0.01269462052732706f, 0.014169362373650074f, 0.014580885879695415f, 0.016397224739193916f, 0.013755660504102707f, 0.011799021624028683f, 0.01051339041441679f, 0.01181721780449152f, 0.013456136919558048f, 0.014017706736922264f, 0.010080850683152676f, 0.012851621024310589f, 0.012986749410629272f, 0.011800236999988556f, 0.010215255431830883f, 0.013220410794019699f, 0.011518671177327633f, 0.012868856079876423f, 0.011383512988686562f, 0.012618359178304672f, 0.011970124207437038f, 0.013338386081159115f, 0.01125133316963911f, 0.01578610949218273f, 0.012545670382678509f, 0.012072757817804813f, 0.01379419770091772f, 0.013325264677405357f, 0.009768194518983364f, 0.014016608707606792f, 0.010883870534598827f, 0.016591312363743782f, 0.012937808409333229f, 0.01116438489407301f, 0.011087484657764435f, 0.015146679244935513f, 0.011774491518735886f, 0.013441328890621662f, 0.012517472729086876f, 0.010679422877728939f, 0.012718280777335167f, 0.012140571139752865f, 0.011639179661870003f, 0.011540352366864681f, 0.01170759741216898f, 0.012929118238389492f, 0.011319159530103207f, 0.012645457871258259f, 0.010167544707655907f, 0.014159896411001682f, 0.01149544958025217f, 0.013838094659149647f, 0.015912938863039017f, 0.01173276174813509f, 0.012776839546859264f, 0.014178796671330929f, 0.014479310251772404f, 0.01130013819783926f, 0.010355845093727112f, 0.010596690699458122f, 0.012093562632799149f, 0.013048534281551838f, 0.012119616381824017f, 0.01345524750649929f, 0.011121873743832111f, 0.01109055895358324f, 0.01269190851598978f, 0.012418295256793499f, 0.01619456335902214f, 0.011813276447355747f, 0.013532926328480244f, 0.01154434122145176f, 0.01392374001443386f, 0.012635968625545502f, 0.012264305725693703f, 0.011540855281054974f, 0.013878087513148785f, 0.011216406710445881f, 0.01121774036437273f, 0.010639853775501251f, 0.014036014676094055f, 0.009858538396656513f, 0.013947410508990288f, 0.013898389413952827f, 0.01703350432217121f, 0.011720274575054646f, 0.014119233936071396f, 0.0099926283583045f, 0.01640777662396431f, 0.012663798406720161f, 0.013322938233613968f, 0.012655099853873253f, 0.012994520366191864f, 0.011889389716088772f, 0.011541268788278103f, 0.013809234835207462f);
static const ai_layer_format_type conv2d_8_l_out_ch_format_const_layer_format_type = AI_LAYER_FORMAT_CHANNEL_LAST_VALID;


static const ai_i8 gemm_10_t_in_0_fmt_zero_const_s8 = -128;
static const ai_i8 gemm_10_t_out_0_fmt_zero_const_s8 = 22;
static const ai_u16 gemm_10_t_in_0_shape_ch_const_u16 = 144;
static const ai_u16 gemm_10_t_out_0_shape_ch_const_u16 = 36;
static const ai_u32 gemm_10_t_out_0_shape_h_w_prod_const_u32 = 1;
static const ai_float gemm_10_t_in_0_fmt_scale_const_f32 = 0.002285665599629283f;
static const ai_float gemm_10_t_out_0_fmt_scale_const_f32 = 0.040261153131723404f;
static const ai_float gemm_10_t_weight_0_fmt_scale_const_f32 = 0.008322267793118954f;
STAI_API_ENTRY
stai_return_code stai_network_run(
  stai_network* network,
  const stai_run_mode mode)
{
   STAI_UNUSED(mode)
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)

  _STAI_SET_ERROR(net_ctx, (net_ctx->_flags & STAI_FLAG_ACTIVATIONS) != STAI_FLAG_ACTIVATIONS,
        STAI_ERROR_NETWORK_INVALID_ACTIVATIONS_PTR, net_ctx->_return_code)

  _STAI_SET_ERROR(net_ctx, (net_ctx->_flags & STAI_FLAG_INPUTS) != STAI_FLAG_INPUTS,
                  STAI_ERROR_NETWORK_INVALID_IN_PTR, net_ctx->_return_code)
  _STAI_SET_ERROR(net_ctx, (net_ctx->_flags & STAI_FLAG_OUTPUTS) != STAI_FLAG_OUTPUTS,
                  STAI_ERROR_NETWORK_INVALID_OUT_PTR, net_ctx->_return_code)

  _STAI_SET_ERROR(net_ctx, (net_ctx->_flags & STAI_FLAG_WEIGHTS) != STAI_FLAG_WEIGHTS,
                  STAI_ERROR_NETWORK_INVALID_WEIGHTS_PTR, net_ctx->_return_code)


  /* LITE_KERNEL_SECTION BEGIN conv2d_0 */
  {
      const ai_i8* conv2d_0_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_inputs[0] + 0);
    const ai_i8* conv2d_0_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 0);
    const ai_i32* conv2d_0_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 324);
    ai_i8* conv2d_0_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 16848);
    ai_i16* conv2d_0_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(0, 1, {(stai_ptr) conv2d_0_t_in_0_ptr_const_s8});
    
  forward_lite_conv2d_sssa8_ch(conv2d_0_t_in_0_ptr_const_s8, conv2d_0_t_in_0_shape_w_const_u16, conv2d_0_t_in_0_shape_h_const_u16, conv2d_0_t_in_0_shape_ch_const_u16, conv2d_0_t_weight_0_ptr_const_s8, conv2d_0_t_out_0_shape_ch_const_u16, conv2d_0_t_weight_0_shape_w_const_u16, conv2d_0_t_weight_0_shape_h_const_u16, conv2d_0_l_stride_1_const_u16, conv2d_0_l_stride_0_const_u16, conv2d_0_l_pad_W_0_const_s32, conv2d_0_l_pad_H_0_const_s32, conv2d_0_t_weight_1_ptr_const_s32, conv2d_0_t_in_0_fmt_zero_const_s8, conv2d_0_t_out_0_fmt_zero_const_s8, conv2d_0_t_in_0_fmt_scale_const_f32, conv2d_0_t_out_0_fmt_scale_const_f32, conv2d_0_t_weight_0_fmt_scale_const_f32, conv2d_0_l_out_ch_format_const_layer_format_type, conv2d_0_t_out_0_ptr_s8, conv2d_0_t_out_0_shape_w_const_u16, conv2d_0_t_out_0_shape_h_const_u16, 1, 352, conv2d_0_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(0, 1, {(stai_ptr) conv2d_0_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_0 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_1_pad_before */
  {
      const ai_ptr conv2d_1_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 16848);
    ai_ptr conv2d_1_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 11736);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(1, 1, {(stai_ptr) conv2d_1_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_1_pad_before_t_in_0_ptr_const_ptr, conv2d_1_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_1_pad_before_v_pad_constant_value_const_s8), conv2d_1_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_1_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(720), (ai_i32)(792), (ai_i32)(792), (ai_i32)(36), (ai_i32)(36));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(1, 1, {(stai_ptr) conv2d_1_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_1_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_1 */
  {
      const ai_i8* conv2d_1_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 11736);
    const ai_i8* conv2d_1_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 468);
    const ai_i32* conv2d_1_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 12132);
    ai_i8* conv2d_1_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 11016);
    ai_i16* conv2d_1_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 352);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(1, 1, {(stai_ptr) conv2d_1_t_in_0_ptr_const_s8});
    
  forward_lite_conv2d_deep_3x3_sssa8_ch(conv2d_1_t_in_0_ptr_const_s8, conv2d_1_t_in_0_shape_w_const_u16, conv2d_1_t_in_0_shape_h_const_u16, conv2d_1_t_in_0_shape_ch_const_u16, conv2d_1_t_weight_0_ptr_const_s8, conv2d_1_t_out_0_shape_ch_const_u16, conv2d_1_t_weight_1_ptr_const_s32, conv2d_1_t_in_0_fmt_zero_const_s8, conv2d_1_t_out_0_fmt_zero_const_s8, conv2d_1_t_in_0_fmt_scale_const_f32, conv2d_1_t_out_0_fmt_scale_const_f32, conv2d_1_t_weight_0_fmt_scale_const_f32, conv2d_1_l_out_ch_format_const_layer_format_type, conv2d_1_t_out_0_ptr_s8, conv2d_1_t_out_0_shape_w_const_u16, conv2d_1_t_out_0_shape_h_const_u16, 1, 1632, conv2d_1_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(1, 1, {(stai_ptr) conv2d_1_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_1 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_2_pad_before */
  {
      const ai_ptr conv2d_2_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 11016);
    ai_ptr conv2d_2_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 5904);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(2, 1, {(stai_ptr) conv2d_2_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_2_pad_before_t_in_0_ptr_const_ptr, conv2d_2_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_2_pad_before_v_pad_constant_value_const_s8), conv2d_2_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_2_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(720), (ai_i32)(792), (ai_i32)(792), (ai_i32)(0), (ai_i32)(72));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(2, 1, {(stai_ptr) conv2d_2_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_2_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_2 */
  {
      const ai_i8* conv2d_2_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 5904);
    const ai_i8* conv2d_2_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 12276);
    const ai_i32* conv2d_2_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 35604);
    ai_i8* conv2d_2_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 5184);
    ai_i16* conv2d_2_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(2, 1, {(stai_ptr) conv2d_2_t_in_0_ptr_const_s8});
    
  forward_lite_conv2d_deep_sssa8_ch(conv2d_2_t_in_0_ptr_const_s8, conv2d_2_t_in_0_shape_w_const_u16, conv2d_2_t_in_0_shape_h_const_u16, conv2d_2_t_in_0_shape_ch_const_u16, conv2d_2_t_weight_0_ptr_const_s8, conv2d_2_t_out_0_shape_ch_const_u16, conv2d_2_t_weight_0_shape_w_const_u16, conv2d_2_t_weight_0_shape_h_const_u16, conv2d_2_l_stride_1_const_u16, conv2d_2_l_stride_0_const_u16, conv2d_2_t_weight_1_ptr_const_s32, conv2d_2_t_in_0_fmt_zero_const_s8, conv2d_2_t_out_0_fmt_zero_const_s8, conv2d_2_t_in_0_fmt_scale_const_f32, conv2d_2_t_out_0_fmt_scale_const_f32, conv2d_2_t_weight_0_fmt_scale_const_f32, conv2d_2_l_out_ch_format_const_layer_format_type, conv2d_2_t_out_0_ptr_s8, conv2d_2_t_out_0_shape_w_const_u16, conv2d_2_t_out_0_shape_h_const_u16, 1, 1, 1920, conv2d_2_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(2, 1, {(stai_ptr) conv2d_2_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_2 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_3_pad_before */
  {
      const ai_ptr conv2d_3_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 5184);
    ai_ptr conv2d_3_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 23184);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(3, 1, {(stai_ptr) conv2d_3_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_3_pad_before_t_in_0_ptr_const_ptr, conv2d_3_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_3_pad_before_v_pad_constant_value_const_s8), conv2d_3_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_3_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(720), (ai_i32)(864), (ai_i32)(864), (ai_i32)(72), (ai_i32)(72));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(3, 1, {(stai_ptr) conv2d_3_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_3_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_3 */
  {
      const ai_i8* conv2d_3_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 23184);
    const ai_i8* conv2d_3_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 35892);
    const ai_i32* conv2d_3_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 82548);
    ai_i8* conv2d_3_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 5184);
    ai_i16* conv2d_3_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 1984);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(3, 1, {(stai_ptr) conv2d_3_t_in_0_ptr_const_s8});
    
  forward_lite_conv2d_deep_3x3_sssa8_ch(conv2d_3_t_in_0_ptr_const_s8, conv2d_3_t_in_0_shape_w_const_u16, conv2d_3_t_in_0_shape_h_const_u16, conv2d_3_t_in_0_shape_ch_const_u16, conv2d_3_t_weight_0_ptr_const_s8, conv2d_3_t_out_0_shape_ch_const_u16, conv2d_3_t_weight_1_ptr_const_s32, conv2d_3_t_in_0_fmt_zero_const_s8, conv2d_3_t_out_0_fmt_zero_const_s8, conv2d_3_t_in_0_fmt_scale_const_f32, conv2d_3_t_out_0_fmt_scale_const_f32, conv2d_3_t_weight_0_fmt_scale_const_f32, conv2d_3_l_out_ch_format_const_layer_format_type, conv2d_3_t_out_0_ptr_s8, conv2d_3_t_out_0_shape_w_const_u16, conv2d_3_t_out_0_shape_h_const_u16, 1, 3200, conv2d_3_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(3, 1, {(stai_ptr) conv2d_3_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_3 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_4_pad_before */
  {
      const ai_ptr conv2d_4_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 5184);
    ai_ptr conv2d_4_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 23184);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(4, 1, {(stai_ptr) conv2d_4_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_4_pad_before_t_in_0_ptr_const_ptr, conv2d_4_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_4_pad_before_v_pad_constant_value_const_s8), conv2d_4_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_4_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(720), (ai_i32)(864), (ai_i32)(864), (ai_i32)(72), (ai_i32)(72));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(4, 1, {(stai_ptr) conv2d_4_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_4_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_4 */
  {
      const ai_i8* conv2d_4_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 23184);
    const ai_i8* conv2d_4_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 82836);
    const ai_i32* conv2d_4_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 152820);
    ai_i8* conv2d_4_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 5184);
    ai_i16* conv2d_4_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(4, 1, {(stai_ptr) conv2d_4_t_in_0_ptr_const_s8});
    
  forward_lite_conv2d_deep_sssa8_ch(conv2d_4_t_in_0_ptr_const_s8, conv2d_4_t_in_0_shape_w_const_u16, conv2d_4_t_in_0_shape_h_const_u16, conv2d_4_t_in_0_shape_ch_const_u16, conv2d_4_t_weight_0_ptr_const_s8, conv2d_4_t_out_0_shape_ch_const_u16, conv2d_4_t_weight_0_shape_w_const_u16, conv2d_4_t_weight_0_shape_h_const_u16, conv2d_4_l_stride_1_const_u16, conv2d_4_l_stride_0_const_u16, conv2d_4_t_weight_1_ptr_const_s32, conv2d_4_t_in_0_fmt_zero_const_s8, conv2d_4_t_out_0_fmt_zero_const_s8, conv2d_4_t_in_0_fmt_scale_const_f32, conv2d_4_t_out_0_fmt_scale_const_f32, conv2d_4_t_weight_0_fmt_scale_const_f32, conv2d_4_l_out_ch_format_const_layer_format_type, conv2d_4_t_out_0_ptr_s8, conv2d_4_t_out_0_shape_w_const_u16, conv2d_4_t_out_0_shape_h_const_u16, 1, 1, 3488, conv2d_4_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(4, 1, {(stai_ptr) conv2d_4_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_4 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_5_pad_before */
  {
      const ai_ptr conv2d_5_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 5184);
    ai_ptr conv2d_5_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 19224);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(5, 1, {(stai_ptr) conv2d_5_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_5_pad_before_t_in_0_ptr_const_ptr, conv2d_5_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_5_pad_before_v_pad_constant_value_const_s8), conv2d_5_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_5_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1080), (ai_i32)(1296), (ai_i32)(1296), (ai_i32)(108), (ai_i32)(108));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(5, 1, {(stai_ptr) conv2d_5_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_5_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_5 */
  {
      const ai_i8* conv2d_5_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 19224);
    const ai_i8* conv2d_5_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 153252);
    const ai_i32* conv2d_5_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 258228);
    ai_i8* conv2d_5_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 5184);
    ai_i16* conv2d_5_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(5, 1, {(stai_ptr) conv2d_5_t_in_0_ptr_const_s8});
    
  forward_lite_conv2d_deep_3x3_sssa8_ch(conv2d_5_t_in_0_ptr_const_s8, conv2d_5_t_in_0_shape_w_const_u16, conv2d_5_t_in_0_shape_h_const_u16, conv2d_5_t_in_0_shape_ch_const_u16, conv2d_5_t_weight_0_ptr_const_s8, conv2d_5_t_out_0_shape_ch_const_u16, conv2d_5_t_weight_1_ptr_const_s32, conv2d_5_t_in_0_fmt_zero_const_s8, conv2d_5_t_out_0_fmt_zero_const_s8, conv2d_5_t_in_0_fmt_scale_const_f32, conv2d_5_t_out_0_fmt_scale_const_f32, conv2d_5_t_weight_0_fmt_scale_const_f32, conv2d_5_l_out_ch_format_const_layer_format_type, conv2d_5_t_out_0_ptr_s8, conv2d_5_t_out_0_shape_w_const_u16, conv2d_5_t_out_0_shape_h_const_u16, 1, 4768, conv2d_5_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(5, 1, {(stai_ptr) conv2d_5_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_5 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_6_pad_before */
  {
      const ai_ptr conv2d_6_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 5184);
    ai_ptr conv2d_6_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 19224);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(6, 1, {(stai_ptr) conv2d_6_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_6_pad_before_t_in_0_ptr_const_ptr, conv2d_6_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_6_pad_before_v_pad_constant_value_const_s8), conv2d_6_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_6_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(1080), (ai_i32)(1296), (ai_i32)(1296), (ai_i32)(0), (ai_i32)(216));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(6, 1, {(stai_ptr) conv2d_6_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_6_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_6 */
  {
      const ai_i8* conv2d_6_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 19224);
    const ai_i8* conv2d_6_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 258660);
    const ai_i32* conv2d_6_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 398628);
    ai_i8* conv2d_6_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 14184);
    ai_i16* conv2d_6_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(6, 1, {(stai_ptr) conv2d_6_t_in_0_ptr_const_s8});
    
  forward_lite_conv2d_deep_sssa8_ch(conv2d_6_t_in_0_ptr_const_s8, conv2d_6_t_in_0_shape_w_const_u16, conv2d_6_t_in_0_shape_h_const_u16, conv2d_6_t_in_0_shape_ch_const_u16, conv2d_6_t_weight_0_ptr_const_s8, conv2d_6_t_out_0_shape_ch_const_u16, conv2d_6_t_weight_0_shape_w_const_u16, conv2d_6_t_weight_0_shape_h_const_u16, conv2d_6_l_stride_1_const_u16, conv2d_6_l_stride_0_const_u16, conv2d_6_t_weight_1_ptr_const_s32, conv2d_6_t_in_0_fmt_zero_const_s8, conv2d_6_t_out_0_fmt_zero_const_s8, conv2d_6_t_in_0_fmt_scale_const_f32, conv2d_6_t_out_0_fmt_scale_const_f32, conv2d_6_t_weight_0_fmt_scale_const_f32, conv2d_6_l_out_ch_format_const_layer_format_type, conv2d_6_t_out_0_ptr_s8, conv2d_6_t_out_0_shape_w_const_u16, conv2d_6_t_out_0_shape_h_const_u16, 1, 1, 5056, conv2d_6_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(6, 1, {(stai_ptr) conv2d_6_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_6 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_7_pad_before */
  {
      const ai_ptr conv2d_7_pad_before_t_in_0_ptr_const_ptr = (ai_ptr)(net_ctx->_activations[0] + 14184);
    ai_ptr conv2d_7_pad_before_t_out_0_ptr_ptr = (ai_ptr)(net_ctx->_activations[0] + 10152);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(7, 1, {(stai_ptr) conv2d_7_pad_before_t_in_0_ptr_const_ptr});
    
  forward_lite_pad_constant(conv2d_7_pad_before_t_in_0_ptr_const_ptr, conv2d_7_pad_before_t_out_0_ptr_ptr, (ai_handle)(conv2d_7_pad_before_v_pad_constant_value_const_s8), conv2d_7_pad_before_t_in_0_fmt_bitsize_const_s16, conv2d_7_pad_before_t_in_0_shape_h_const_u32, (ai_i32)(1), (ai_i32)(720), (ai_i32)(1008), (ai_i32)(1008), (ai_i32)(144), (ai_i32)(144));
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(7, 1, {(stai_ptr) conv2d_7_pad_before_t_out_0_ptr_ptr});
  }
  /* LITE_KERNEL_SECTION END conv2d_7_pad_before */
  /* LITE_KERNEL_SECTION BEGIN conv2d_7 */
  {
      const ai_i8* conv2d_7_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 10152);
    const ai_i8* conv2d_7_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 399204);
    const ai_i32* conv2d_7_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 585828);
    ai_i8* conv2d_7_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 25560);
    ai_i16* conv2d_7_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 19224);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(7, 1, {(stai_ptr) conv2d_7_t_in_0_ptr_const_s8});
    
  forward_lite_conv2d_deep_3x3_sssa8_ch(conv2d_7_t_in_0_ptr_const_s8, conv2d_7_t_in_0_shape_w_const_u16, conv2d_7_t_in_0_shape_h_const_u16, conv2d_7_t_in_0_shape_ch_const_u16, conv2d_7_t_weight_0_ptr_const_s8, conv2d_7_t_out_0_shape_ch_const_u16, conv2d_7_t_weight_1_ptr_const_s32, conv2d_7_t_in_0_fmt_zero_const_s8, conv2d_7_t_out_0_fmt_zero_const_s8, conv2d_7_t_in_0_fmt_scale_const_f32, conv2d_7_t_out_0_fmt_scale_const_f32, conv2d_7_t_weight_0_fmt_scale_const_f32, conv2d_7_l_out_ch_format_const_layer_format_type, conv2d_7_t_out_0_ptr_s8, conv2d_7_t_out_0_shape_w_const_u16, conv2d_7_t_out_0_shape_h_const_u16, 1, 6336, conv2d_7_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(7, 1, {(stai_ptr) conv2d_7_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_7 */
  /* LITE_KERNEL_SECTION BEGIN conv2d_8 */
  {
      const ai_i8* conv2d_8_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 25560);
    const ai_i8* conv2d_8_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 586404);
    const ai_i32* conv2d_8_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 607140);
    ai_i8* conv2d_8_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_activations[0] + 5184);
    ai_i16* conv2d_8_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(8, 1, {(stai_ptr) conv2d_8_t_in_0_ptr_const_s8});
    
  forward_lite_pw_sssa8_ch(conv2d_8_t_in_0_ptr_const_s8, conv2d_8_t_in_0_shape_w_const_u16, conv2d_8_t_in_0_shape_h_const_u16, conv2d_8_l_stride_1_const_u16, conv2d_8_l_stride_0_const_u16, conv2d_8_t_in_0_shape_ch_const_u16, conv2d_8_t_weight_0_ptr_const_s8, conv2d_8_t_out_0_shape_ch_const_u16, conv2d_8_t_weight_1_ptr_const_s32, conv2d_8_t_in_0_fmt_zero_const_s8, conv2d_8_t_out_0_fmt_zero_const_s8, conv2d_8_t_in_0_fmt_scale_const_f32, conv2d_8_t_out_0_fmt_scale_const_f32, conv2d_8_t_weight_0_fmt_scale_const_f32, conv2d_8_l_out_ch_format_const_layer_format_type, conv2d_8_t_out_0_ptr_s8, 1, 1152, conv2d_8_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(8, 1, {(stai_ptr) conv2d_8_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END conv2d_8 */
  /* LITE_KERNEL_SECTION BEGIN pool_9 */
  {
    
  forward_lite_ap_integer_INT8_pool_9(net_ctx);
  }
  /* LITE_KERNEL_SECTION END pool_9 */
  /* LITE_KERNEL_SECTION BEGIN gemm_10 */
  {
      ai_i8* gemm_10_t_out_0_ptr_s8 = (ai_i8*)(net_ctx->_outputs[0] + 0);
    const ai_i8* gemm_10_t_in_0_ptr_const_s8 = (ai_i8*)(net_ctx->_activations[0] + 10224);
    const ai_i8* gemm_10_t_weight_0_ptr_const_s8 = (ai_i8*)(net_ctx->_weights[0] + 607716);
    const ai_i32* gemm_10_t_weight_1_ptr_const_s32 = (ai_i32*)(net_ctx->_weights[0] + 612900);
    ai_i16* gemm_10_t_scratch_0_ptr_s16 = (ai_i16*)(net_ctx->_activations[0] + 0);
  
  _STAI_NETWORK_EVENT_NODE_START_CB(10, 1, {(stai_ptr) gemm_10_t_in_0_ptr_const_s8});
    
  forward_lite_dense_is8os8ws8(gemm_10_t_out_0_ptr_s8, gemm_10_t_in_0_ptr_const_s8, gemm_10_t_weight_0_ptr_const_s8, gemm_10_t_weight_1_ptr_const_s32, gemm_10_t_in_0_fmt_zero_const_s8, gemm_10_t_out_0_fmt_zero_const_s8, gemm_10_t_in_0_shape_ch_const_u16, gemm_10_t_out_0_shape_ch_const_u16, gemm_10_t_out_0_shape_h_w_prod_const_u32, gemm_10_t_in_0_fmt_scale_const_f32, gemm_10_t_out_0_fmt_scale_const_f32, gemm_10_t_weight_0_fmt_scale_const_f32, gemm_10_t_scratch_0_ptr_s16);
    
  _STAI_NETWORK_EVENT_NODE_STOP_CB(10, 1, {(stai_ptr) gemm_10_t_out_0_ptr_s8});
  }
  /* LITE_KERNEL_SECTION END gemm_10 */
  return net_ctx->_return_code;
}

/*****************************************************************************/
/*  Getters APIs Section  */
STAI_API_ENTRY
stai_size stai_network_get_context_size()
{
  return (stai_size)STAI_NETWORK_CONTEXT_SIZE;
}

#if defined(HAVE_NETWORK_INFO)
STAI_API_ENTRY
stai_return_code stai_network_get_info(
  stai_network* network,
  stai_network_info* info)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)
  _STAI_SET_ERROR(net_ctx, info==NULL, STAI_ERROR_NETWORK_INVALID_INFO, net_ctx->_return_code)

  // Copy of network info struct
  *info = g_network_info;

  return STAI_SUCCESS;
}
#endif


STAI_API_ENTRY
stai_return_code stai_network_get_activations(
  stai_network* network, stai_ptr* activations, stai_size* n_activations)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)

  _STAI_SET_ERROR(net_ctx, !n_activations, STAI_ERROR_NETWORK_INVALID_API_ARGUMENTS, net_ctx->_return_code)
  *n_activations = STAI_NETWORK_ACTIVATIONS_NUM;
for (stai_size idx=0; activations && (idx<STAI_NETWORK_ACTIVATIONS_NUM); idx++) {
    // get address of the activations buffers
    activations[idx] = net_ctx->_activations[idx];
  }return net_ctx->_return_code;
}


STAI_API_ENTRY
stai_return_code stai_network_get_weights(
  stai_network* network, stai_ptr* weights, stai_size* n_weights)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)
  _STAI_SET_ERROR(net_ctx, !n_weights, STAI_ERROR_NETWORK_INVALID_API_ARGUMENTS, net_ctx->_return_code)
  *n_weights = STAI_NETWORK_WEIGHTS_NUM;
for (stai_size idx=0; weights && (idx<STAI_NETWORK_WEIGHTS_NUM); idx++) {
    // get address of the weights buffers
    weights[idx] = net_ctx->_weights[idx];
  }return net_ctx->_return_code;
}


STAI_API_ENTRY
stai_return_code stai_network_get_inputs(
  stai_network* network, stai_ptr* inputs, stai_size* n_inputs)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)
  _STAI_SET_ERROR(net_ctx, !n_inputs, STAI_ERROR_NETWORK_INVALID_API_ARGUMENTS, net_ctx->_return_code)
  *n_inputs = STAI_NETWORK_IN_NUM;
  for (stai_size idx=0; inputs && (idx<STAI_NETWORK_IN_NUM); idx++) {
    inputs[idx] = net_ctx->_inputs[idx];
  }
  return net_ctx->_return_code;
}


STAI_API_ENTRY
stai_return_code stai_network_get_outputs(
  stai_network* network, stai_ptr* outputs, stai_size* n_outputs)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)
  _STAI_SET_ERROR(net_ctx, !n_outputs, STAI_ERROR_NETWORK_INVALID_API_ARGUMENTS, net_ctx->_return_code)
  *n_outputs = STAI_NETWORK_OUT_NUM;
  for (stai_size idx=0; outputs && (idx<STAI_NETWORK_OUT_NUM); idx++) {
    outputs[idx] = net_ctx->_outputs[idx];
  }
  return net_ctx->_return_code;
}


STAI_API_ENTRY
stai_return_code stai_network_get_error(
  stai_network* network)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)

  /* return 1st generated error or STAI_SUCCESS if no errors so far */
  return net_ctx->_return_code;
}


STAI_API_ENTRY
stai_return_code stai_network_get_states(
  stai_network* network, stai_ptr* states, stai_size* n_states)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)
  _STAI_SET_ERROR(net_ctx, !n_states, STAI_ERROR_NETWORK_INVALID_API_ARGUMENTS, net_ctx->_return_code)
  /* get the number of internals states (supporting multi-heap also for internal states) */
  *n_states = STAI_NETWORK_STATES_NUM;

  STAI_UNUSED(states)
return net_ctx->_return_code;
}


/*****************************************************************************/
/*  Setters APIs Section  */

STAI_API_ENTRY
stai_return_code stai_network_set_activations(
  stai_network* network,
  const stai_ptr* activations,
  const stai_size n_activations)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)
const uintptr_t _activations_alignment[] = STAI_NETWORK_ACTIVATIONS_ALIGNMENTS;
  STAI_PRINT("  [stai_network_set_activations] network(%p) activations[%d]: %p\n\n", net_ctx, n_activations, activations)
  _STAI_SET_ERROR(net_ctx, !activations,
                  STAI_ERROR_NETWORK_INVALID_API_ARGUMENTS, net_ctx->_return_code)
  _STAI_SET_ERROR(net_ctx, n_activations!=STAI_NETWORK_ACTIVATIONS_NUM,
                  STAI_ERROR_NETWORK_INVALID_ACTIVATIONS_NUM, net_ctx->_return_code)

  for (stai_size idx=0; activations && idx<STAI_NETWORK_ACTIVATIONS_NUM; idx++) {
    STAI_PRINT("  activation[%d]: %p\n", idx, activations[idx])
    _STAI_SET_ERROR(net_ctx, activations[idx]==NULL,
                    STAI_ERROR_NETWORK_INVALID_ACTIVATIONS_PTR, net_ctx->_return_code)
    _STAI_SET_ERROR(net_ctx, ((uintptr_t)activations[idx]) & (_activations_alignment[idx]-1),
                    STAI_ERROR_INVALID_BUFFER_ALIGNMENT, net_ctx->_return_code)
    net_ctx->_activations[idx] = activations[idx];
  }
  net_ctx->_inputs[0] = activations[0] + 51644;

  net_ctx->_outputs[0] = activations[0] + 5184;
_stai_network_check(net_ctx);
  return net_ctx->_return_code;
}


STAI_API_ENTRY
stai_return_code stai_network_set_weights(
  stai_network* network,
  const stai_ptr* weights,
  const stai_size n_weights)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)
const uintptr_t _weights_alignment[] = STAI_NETWORK_WEIGHTS_ALIGNMENTS;
  _STAI_SET_ERROR(net_ctx, !weights,
                  STAI_ERROR_NETWORK_INVALID_API_ARGUMENTS, net_ctx->_return_code)
  _STAI_SET_ERROR(net_ctx, n_weights!=STAI_NETWORK_WEIGHTS_NUM,
                  STAI_ERROR_NETWORK_INVALID_WEIGHTS_NUM, net_ctx->_return_code)
  for (stai_size idx=0; weights && idx<STAI_NETWORK_WEIGHTS_NUM; idx++) {
    STAI_PRINT("  weight[%d]: %p\n", idx, weights[idx])
    _STAI_SET_ERROR(net_ctx, weights[idx]==NULL,
                    STAI_ERROR_NETWORK_INVALID_WEIGHTS_PTR, net_ctx->_return_code)
    _STAI_SET_ERROR(net_ctx, ((uintptr_t)weights[idx]) & (_weights_alignment[idx]-1),
                    STAI_ERROR_INVALID_BUFFER_ALIGNMENT, net_ctx->_return_code)
    net_ctx->_weights[idx] = weights[idx];
  }_stai_network_check(net_ctx);
  return net_ctx->_return_code;
}


STAI_API_ENTRY
stai_return_code stai_network_set_inputs(
  stai_network* network,
  const stai_ptr* inputs,
  const stai_size n_inputs)
{
  const uintptr_t _inputs_alignment[] = STAI_NETWORK_IN_ALIGNMENTS;
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)
  _STAI_SET_ERROR(net_ctx, !inputs,
                  STAI_ERROR_NETWORK_INVALID_API_ARGUMENTS, net_ctx->_return_code)
  _STAI_SET_ERROR(net_ctx, n_inputs!=STAI_NETWORK_IN_NUM,
                  STAI_ERROR_NETWORK_INVALID_IN_NUM, net_ctx->_return_code)

  for (stai_size idx=0; inputs && idx<STAI_NETWORK_IN_NUM; idx++) {
    STAI_PRINT("  input[%d]: %p\n", idx, inputs[idx])
    _STAI_SET_ERROR(net_ctx, inputs[idx]==NULL,
                    STAI_ERROR_NETWORK_INVALID_IN_PTR, net_ctx->_return_code)
    _STAI_SET_ERROR(net_ctx, ((uintptr_t)inputs[idx]) & (_inputs_alignment[idx]-1),
                    STAI_ERROR_INVALID_BUFFER_ALIGNMENT, net_ctx->_return_code)
    net_ctx->_inputs[idx] = inputs[idx];
  }

  _stai_network_check(net_ctx);
  return net_ctx->_return_code;
}


STAI_API_ENTRY
stai_return_code stai_network_set_outputs(
  stai_network* network,
  const stai_ptr* outputs,
  const stai_size n_outputs)
{
  const uintptr_t _outputs_alignment[] = STAI_NETWORK_OUT_ALIGNMENTS;
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)
  _STAI_SET_ERROR(net_ctx, !outputs,
                  STAI_ERROR_NETWORK_INVALID_API_ARGUMENTS, net_ctx->_return_code)
  _STAI_SET_ERROR(net_ctx, n_outputs!=STAI_NETWORK_OUT_NUM,
                  STAI_ERROR_NETWORK_INVALID_OUT_NUM, net_ctx->_return_code)

  for (stai_size idx=0; outputs && idx<n_outputs; idx++) {
    STAI_PRINT("  output[%d]: %p\n", idx, outputs[idx])
    _STAI_SET_ERROR(net_ctx, outputs[idx]==NULL,
                    STAI_ERROR_NETWORK_INVALID_OUT_PTR, net_ctx->_return_code)
    _STAI_SET_ERROR(net_ctx, ((uintptr_t)outputs[idx]) & (_outputs_alignment[idx]-1),
                    STAI_ERROR_INVALID_BUFFER_ALIGNMENT, net_ctx->_return_code)
    net_ctx->_outputs[idx] = outputs[idx];
  }

  _stai_network_check(net_ctx);
  return net_ctx->_return_code;
}


STAI_API_ENTRY
stai_return_code stai_network_set_states(
  stai_network* network,
  const stai_ptr* states,
  const stai_size n_states)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)

  STAI_UNUSED(states)
  STAI_UNUSED(n_states)
_stai_network_check(net_ctx);
  return net_ctx->_return_code;
}

STAI_API_ENTRY
stai_return_code stai_network_set_callback(
  stai_network* network, const stai_event_cb cb, void* cb_cookie)
{
  _STAI_CONTEXT_ACQUIRE(net_ctx, network)
  STAI_PRINT("  set_callback %p cb %p cookie %p\n", net_ctx, cb, cb_cookie)
  // _STAI_SET_ERROR(net_ctx, cb==NULL, STAI_ERROR_NETWORK_INVALID_CALLBACK, net_ctx->_return_code)
  net_ctx->_callback = cb;
  net_ctx->_callback_cookie = cb_cookie;
  return net_ctx->_return_code;
}

#undef _STAI_SET_ERROR
#undef _STAI_CONTEXT_ALIGNMENT
#undef _STAI_CONTEXT_ACQUIRE
#undef _STAI_NETWORK_EVENT_NODE_START_CB
#undef _STAI_NETWORK_EVENT_NODE_STOP_CB
#undef _STAI_NETWORK_MODEL_SIGNATURE
#undef _STAI_NETWORK_DATETIME
#undef _STAI_NETWORK_COMPILE_DATETIME

