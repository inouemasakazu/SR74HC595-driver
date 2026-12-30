/****************************************************************************************************
 * @file    sr74hc595.h
 * @brief   74HC595 SIPO(Serial-In Parallel-Out)に対応するシフトレジスタ制御用のデバイスドライバ。
 * @details
 *  8bitシフトレジスタの 74HC595 固有の機能を抽象化し、動作環境に依存しないソフトウェアモジュールとして提供します。
 *
 * @note
 *  - データ転送時の通信方式（GPIO / SPI /DMA）は本ドライバの責務とはしません。
 *    転送データの管理・通信方式の管理を責務として、動作環境・回路構成に応じた通信方式（GPIO / SPI /DMA）に対応します。
 *  - 本ドライバは動的メモリ確保（malloc / free）を一切使用しません。
 *
 * @author  Masakazu Inoue
 * @date    2026/03/11
 ****************************************************************************************************
 * @note
 * シフトレジスタの制御に必要な関数を定義する。
 ****************************************************************************************************/
#ifndef __SR74HC595_H__
#define __SR74HC595_H__

/****************************************************************************************************
 * Public include
 ****************************************************************************************************/
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/****************************************************************************************************
 * Public define
 ****************************************************************************************************/

#ifndef SR74HC595_CASCADE_COUNT_MAX
    /** カスケード接続の最大数 */
    #define SR74HC595_CASCADE_COUNT_MAX 5
#endif

/****************************************************************************************************
 * Public typedef
 ****************************************************************************************************/

 /** ドライバのリターンコード */
typedef enum
{
    SR74HC595_OK = 0,
    SR74HC595_ERROR_NOT_INIT,
    SR74HC595_ERROR_INVALID_INSTANCE,
    SR74HC595_ERROR_INVALID_ARGUMENT,
    SR74HC595_ERROR_BUSY,
    SR74HC595_ERROR_INTERFACE_FAIL,
    SR74HC595_CODE_MAX
} sr74hc595_code_t;

/** ドライバの状態 */
typedef enum
{
    SR74HC595_STATE_UNINIT = 0,
    SR74HC595_STATE_IDLE,
    SR74HC595_STATE_BUSY,
    SR74HC595_STATE_ERROR
} sr74hc595_state_t;

/** ビットオーダーを指定する列挙子 */
typedef enum
{
    SR74HC595_BIT_ORDER_MSB_FIRST = 0,
    SR74HC595_BIT_ORDER_LSB_FIRST
} sr74hc595_bit_order_t;

/** カスケード接続時の接続順を指定する列挙子 */
typedef enum
{
    SR74HC595_CASCADE_NORMAL = 0,
    SR74HC595_CASCADE_REVERSE
} sr74hc595_cascade_order_t;

/**
 * @brief 転送完了通知のコールバック型
 * @param ctx    ドライバインスタンスのコンテキストポインタ
 * @param status 転送結果（0: 正常完了, 非0: 転送エラー）
 */
typedef void (*sr74hc595_transfer_complete_cb_t)(void *ctx, uint8_t status);

/**
 * @brief インタフェース定義
 */
typedef struct
{
    /**
     * @brief 転送開始
     * @note  同期処理による転送を行う場合は、関数内で transfer_cb() の呼び出し後にリターンしてください。
     *        非同期処理の場合は、`transfer()`の起動後、即座にリターンし完了割り込み内で transfer_cb() の呼び出してを行ってください。
     */
    uint8_t (*transfer)(const uint8_t *p, uint32_t s, sr74hc595_transfer_complete_cb_t transfer_cb, void *ctx);

    /**
     * @brief ラッチ（RCLK）パルス出力
     * @note  transfer() によるデータの転送後に transfer_cb() を起動し、シフトレジスタに対してラッチ制御を要求します。
     */
    uint8_t (*latch)(void);

    /**
     * @brief クリア（SRCLR）パルス出力
     * @note  シフトレジスタに転送したデータをクリアするパルスの出力を実行します。
     *        未設定の場合でも、本ドライバの使用は可能です。
     */
    uint8_t (*clear)(void);

    /**
     * @brief イネーブル（OE）制御用パルス出力
     * @note  シフトレジスタのパラレル出力の状態を制御（出力イネーブル／ディセーブル）するパルスの出力を実行します。
     *        未設定の場合でも、本ドライバの使用は可能です。
     */
    uint8_t (*enable)(bool is_enable);
} sr74hc595_interface_t;


/**
 * @brief 初期化コンフィグパラメータ構造体
 */
typedef struct
{
    uint32_t                   cascade_count;
    sr74hc595_bit_order_t      bit_order;
    sr74hc595_cascade_order_t  cascade_order;
    sr74hc595_interface_t      interface;
} sr74hc595_config_t;


/**
 * @brief ドライバインスタンス構造体
 */
typedef struct
{
    volatile sr74hc595_state_t state;
    uint8_t                    transfer_buf[SR74HC595_CASCADE_COUNT_MAX];

    uint32_t                   cascade_count;
    sr74hc595_bit_order_t      bit_order;
    sr74hc595_cascade_order_t  cascade_order;
    sr74hc595_interface_t      interface;
} sr74hc595_t;

/****************************************************************************************************
 * Public Global Variables
 ****************************************************************************************************/

/****************************************************************************************************
 * Public Prototype Declaration
 ****************************************************************************************************/

/**
 * @brief ドライバ初期化
 * @param ins インスタンスのポインタ
 * @param cfg コンフィグパラメータのポインタ
 * @return SR74HC595_OK: 正常終了, 
 *         SR74HC595_ERROR_INVALID_INSTANCE: インスタンス不正,
 *         SR74HC595_ERROR_INVALID_ARGUMENT: 引数不正,
 */
sr74hc595_code_t sr74hc595_init(sr74hc595_t *ins, const sr74hc595_config_t *cfg);

/**
 * @brief ドライバ初期化解除
 */
sr74hc595_code_t sr74hc595_deinit(sr74hc595_t *ins);

/**
 * @brief シフトレジスタへのデータ転送・ラッチ制御
 * @param ins インスタンスのポインタ
 * @param p   転送データの先頭ポインタ
 * @param len 転送データのデータ長
 * @return SR74HC595_OK: 正常終了, 
 *         SR74HC595_ERROR_INVALID_INSTANCE: インスタンス不正,
 *         SR74HC595_ERROR_INVALID_ARGUMENT: 引数不正,
 *         SR74HC595_ERROR_NOT_INIT        : 未初期化のため受付不可,
 *         SR74HC595_ERROR_BUSY            : データ転送中のため受付不可,
 *         SR74HC595_ERROR_INTERFACE_FAIL  : インタフェースの処理失敗による転送不可
 */
sr74hc595_code_t sr74hc595_transfer(sr74hc595_t *ins, const uint8_t *p, uint32_t len);

/**
 * @brief シフトレジスタへ転送済みデータのクリア制御
 */
sr74hc595_code_t sr74hc595_clear(sr74hc595_t *ins);

/**
 * @brief シフトレジスタの出力状態制御
 * @param ins       インスタンスのポインタ
 * @param is_enable true: 出力イネーブル, false: 出力ディセーブル
 */
sr74hc595_code_t sr74hc595_enable(sr74hc595_t *ins, bool is_enable);

#ifdef __cplusplus
}
#endif
#endif  /* __SR74HC595_H__ */