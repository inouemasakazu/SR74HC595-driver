# [74HC595] 8bit SIPOシフトレジスタ デバイスドライバ


## Overview

SIPOシフトレジスタの`74HC595`を対象とした、汎用（マイコン非依存）C言語製デバイスドライバです。


### 主な特徴

- `データ転送`: シフトレジスタに対するデータ転送と、全データの転送完了後にラッチ制御を行います。このデータ転送は、カスケード接続された複数のシフトレジスタに対応します。
- `同期 / 非同期転送に対応`: データの転送期間中は新規の転送要求は排他制御され、コールバックにより転送完了は通知されます。また、データ転送の要求時に元データはドライバ内部のバッファにコピーされます。そのため、データ転送の呼び出し直後から元データは自由に書き換えを行うことができます。
- `ハードウェア非依存`: `74HC595` 固有のロジックはドライバに隠蔽し、ハードウェアに依存する機能はインタフェースにより入れ替え可能なモジュールとして扱っています。そのため、特定のマイコン環境に依存することはありません。
- `動的メモリ不使用（Static Allocation）`: 内部処理に `malloc` / `free` は一切使用しないため、安全性の高い組み込みシステムに適用可能です。
- `マルチインスタンス対応`: インスタンス構造体を複数定義することで、複数の `74HC595` を同時に制御することが可能です。

### 動作環境
- `対象デバイス`: 74HC595（シフトレジスタ）
- `インターフェース`: GPIOによるBit-Bang / SPI / DMA
- `対応言語`: C99以降
- `ターゲットマイコン`: 対象の定めなし
- `メモリ使用量`:
  - `RAM`: インスタンス1つあたり`56byte`消費（32bitアライメント環境でのパディング含む）
  - `動的メモリ`: `0byte`



## Quick Start

```c
#include "sr74hc595.h"

/** インスタンス用構造体の領域を静的確保（56 byte消費） */
static sr74hc595_t s_hc595_gpio;

/** インターフェース（sr74hc595_interface_t）にバインドする関数 */
uint8_t transfer(const uint8_t *p, uint32_t s, sr74hc595_transfer_complete_cb_t transfer_cb, void *ctx)
{
    /* 1. Bit-Bangでデータの出力を行う（IO制御を記述） */

    /* 2. 転送完了コールバックを起動 */
    transfer_cb(ctx, 0);

    return 0;
}

uint8_t latch(void)
{
    /* 3. ラッチパルスの制御 */
    /* （ラッチパルスを出力することで、transfer()内で転送したデータが、シフトレジスタから出力される） */
    return 0;
}


void main(void)
{
    /* インタフェースを設定 */
    /* clear(), enable()は任意（NULL許容） */
    sr74hc595_interface_t hc595_interface = {
        .transfer = transfer,
        .latch    = latch,
        .clear    = NULL,
        .enable   = NULL
    };

    /* configパラメータを設定 */
    sr74hc595_config_t hc595_config = {
        .cascade_count = 1,                                 /**< カスケード接続数 */
        .bit_order     = SR74HC595_BIT_ORDER_MSB_FIRST,     /**< MSBファースト */
        .cascade_order = SR74HC595_CASCADE_NORMAL,          /**< カスケード接続順 */
        .interface     = hc595_interface                    /**< インタフェース */
    };

    /* ドライバ初期化 */
    /* 初期化処理内でconfigパラメータはインスタンスにコピーされる */
    sr74hc595_init(&hc595_gpio, &hc595_config);

    uint8_t byte = 0x55;

    /* データ転送を要求 */
    sr74hc595_transfer(&hc595_gpio, &byte, 1);

    while(1)
    {
        ;
    }
}
```

## API Reference

### 初期化処理

ドライバの初期化を行うため、インスタンスのメモリ初期化と、引数として渡されたconfigパラメータをインスタンスにコピーします。

```h
sr74hc595_code_t sr74hc595_init(sr74hc595_t *ins, const sr74hc595_config_t *cfg);
```

### 初期化解除

インスタンスが保持しているデータ・パラメータの削除を行います。

```h
sr74hc595_code_t sr74hc595_deinit(sr74hc595_t *ins);
```

> [!NOTE]
> データ転送中の初期化解除は禁止しています。


### シフトレジスタへのデータ転送・ラッチ制御

シフトレジスタにデータ転送を開始し、全データの転送完了後にラッチ制御を行います。

```h
sr74hc595_code_t sr74hc595_transfer(sr74hc595_t *ins, const uint8_t *p, uint32_t len);
```


## Version History

| バージョン | 日付 | 概要 |
| ---------- | ---- | ---- |
| v0.1.0     | - | - |