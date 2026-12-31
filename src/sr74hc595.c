/****************************************************************************************************
 * @file    sr74hc595.c
 * @brief   8bit シリアル入力シフトレジスタ制御用プログラム
 * @details このファイルには8bit シリアル入力シフトレジスタの制御機能を提供するモジュールを定義。
 *
 * @author  Masakazu Inoue
 * @date    2026/03/11          新規作成
 ****************************************************************************************************/

/****************************************************************************************************
 * Private include
 ****************************************************************************************************/
#include "sr74hc595.h"

#include <string.h>
#include <stddef.h>

/****************************************************************************************************
 * Private define
 ****************************************************************************************************/

/****************************************************************************************************
 * Private typedef
 ****************************************************************************************************/

/****************************************************************************************************
 * Private Global Variables
 ****************************************************************************************************/

/****************************************************************************************************
 * Private Prototype Declaration
 ****************************************************************************************************/

static uint8_t reverse_bits_u8(uint8_t b);
static void copy_transfer_buffer(sr74hc595_t *ins, const uint8_t *p_src, uint32_t len);
static void on_transfer_complete(void *ctx, uint8_t status);

/**
 * @brief 8bit ビット反転ヘルパ（LSB First 変換用）
 */
static uint8_t reverse_bits_u8(uint8_t b)
{
    b = (uint8_t)(((b & 0xF0U) >> 4U) | ((b & 0x0FU) << 4U));
    b = (uint8_t)(((b & 0xCCU) >> 2U) | ((b & 0x33U) << 2U));
    b = (uint8_t)(((b & 0xAAU) >> 1U) | ((b & 0x55U) << 1U));

    return b;
}

/**
 * @brief 送信データの変換と内部バッファへのデータコピー処理
 */
static void copy_transfer_buffer(sr74hc595_t *ins, const uint8_t *p_src, uint32_t len)
{
    const bool is_reverse_cascade = (SR74HC595_CASCADE_REVERSE     ==  ins->cascade_order);
    const bool is_lsb_first       = (SR74HC595_BIT_ORDER_LSB_FIRST ==  ins->bit_order);

    /* 変換不要（パススルー）の場合は memcpy で高速処理 */
    if (!is_reverse_cascade && !is_lsb_first) {
        (void)memcpy(ins->transfer_buf, p_src, len);
        return;
    }

    /* 変換（lsbへの並び替え、カスケード接続順）しつつ内部バッファにデータをコピー */
    for (uint32_t i = 0U; i < len; i++) {
        uint32_t src_idx = is_reverse_cascade ? (len - 1U - i) : i;
        uint8_t  val     = p_src[src_idx];

        if (is_lsb_first) {
            val = reverse_bits_u8(val);
        }
        ins->transfer_buf[i] = val;
    }
}

/**
 * @brief 転送完了コールバック
 */
static void on_transfer_complete(void *ctx, uint8_t status)
{
    sr74hc595_t *ins = (sr74hc595_t *)ctx;
    if (NULL == ins)
        return;

    switch (status)
    {
    case 0:
        /* 転送成功 */
        /* ラッチ制御 */
        if (0 == ins->interface.latch())
        {
            /* 正常終了したため、ドライバの状態を待機状態に遷移させる */
            ins->state = SR74HC595_STATE_IDLE;
        }
        else
        {
            /* ラッチ制御時にエラー発生のためエラー状態に遷移 */
            ins->state = SR74HC595_STATE_ERROR;
        }
        break;

    default:
        /* 転送エラー発生のためエラー状態に遷移 */
        ins->state = SR74HC595_STATE_ERROR;
        break;
    }

    return;
}

sr74hc595_code_t sr74hc595_init(sr74hc595_t *ins, const sr74hc595_config_t *cfg)
{
    if (NULL == ins)
        return SR74HC595_ERROR_INVALID_INSTANCE;

    if ((NULL == cfg) || (0 == cfg->cascade_count) || (SR74HC595_CASCADE_COUNT_MAX < cfg->cascade_count))
        return SR74HC595_ERROR_INVALID_ARGUMENT;

    if ((NULL == cfg->interface.transfer) || (NULL == cfg->interface.latch))
        return SR74HC595_ERROR_INVALID_ARGUMENT;

    /* メモリ初期化（0クリア） */
    (void)memset(ins, 0, sizeof(*ins));

    /* configパラメータをインスタンスにコピー */
    ins->cascade_count = cfg->cascade_count;
    ins->bit_order     = cfg->bit_order;
    ins->cascade_order = cfg->cascade_order;
    ins->interface     = cfg->interface;

    /* ドライバの状態を待機状態に遷移 */
    ins->state = SR74HC595_STATE_IDLE;

    return SR74HC595_OK;
}

sr74hc595_code_t sr74hc595_deinit(sr74hc595_t *ins)
{
    if (NULL == ins)
        return SR74HC595_ERROR_INVALID_INSTANCE;

    if (SR74HC595_STATE_BUSY == ins->state)
        /* 転送中の初期化解除は受付しない */
        return SR74HC595_ERROR_BUSY;

    /* メモリ初期化（0クリア） */
    (void)memset(ins, 0, sizeof(*ins));

    /* ドライバの状態を未初期化状態に遷移 */
    ins->state = SR74HC595_STATE_UNINIT;

    return SR74HC595_OK;
}

sr74hc595_code_t sr74hc595_transfer(sr74hc595_t *ins, const uint8_t *p, uint32_t len)
{
    if (NULL == ins)
        return SR74HC595_ERROR_INVALID_INSTANCE;

    if ((NULL == p) || (0 == len) || (ins->cascade_count < len))
        return SR74HC595_ERROR_INVALID_ARGUMENT;

    if (SR74HC595_STATE_UNINIT == ins->state)
        /* 未初期化のため受付不可 */
        return SR74HC595_ERROR_NOT_INIT;

    if (SR74HC595_STATE_BUSY == ins->state)
        /* BUSY中の新規転送要求は受付しない（BUYSによる排他制御） */
        return SR74HC595_ERROR_BUSY;

    /* 転送開始前に状態をBUSYに変更 */
    ins->state = SR74HC595_STATE_BUSY;

    /* 内部バッファにデータをコピー */
    copy_transfer_buffer(ins, p, len);

    /* 転送開始 */
    uint8_t retval = ins->interface.transfer(
        &ins->transfer_buf[0],                  /* 転送データ */
        len,                                    /* 転送データ長 */
        on_transfer_complete,                   /* 転送完了コールバック */
        (void *)ins                             /* インスタンスのポインタ */
    );

    if (0 != retval)
    {
        /* エラー発生と判断してドライバの状態を遷移させる */
        ins->state = SR74HC595_STATE_ERROR;
        return SR74HC595_ERROR_INTERFACE_FAIL;
    }

    return SR74HC595_OK;
}

sr74hc595_code_t sr74hc595_clear(sr74hc595_t *ins)
{
    if (NULL == ins)
        return SR74HC595_ERROR_INVALID_INSTANCE;

    if (SR74HC595_STATE_BUSY == ins->state)
        /* 転送中のため実行不可 */
        return SR74HC595_ERROR_BUSY;

    uint8_t retval = 0;

    if (ins->interface.clear)
    {
        retval = ins->interface.clear();
        if (0 != retval)
        {
            return SR74HC595_ERROR_INTERFACE_FAIL;
        }
    }

    return SR74HC595_OK;
}

sr74hc595_code_t sr74hc595_enable(sr74hc595_t *ins, bool is_enable)
{
    if (NULL == ins)
        return SR74HC595_ERROR_INVALID_INSTANCE;

    if (SR74HC595_STATE_BUSY == ins->state)
        /* 転送中のため実行不可 */
        return SR74HC595_ERROR_BUSY;

    uint8_t retval = 0;

    if (ins->interface.enable)
    {
        retval = ins->interface.enable(is_enable);
        if (0 != retval)
        {
            return SR74HC595_ERROR_INTERFACE_FAIL;
        }
    }

    return SR74HC595_OK;
}

/*** end of code ***/