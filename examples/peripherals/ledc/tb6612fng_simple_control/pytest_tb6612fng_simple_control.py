# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
# SPDX-License-Identifier: CC0-1.0
import logging
import os

import pytest
from pytest_embedded_idf.dut import IdfDut
from pytest_embedded_idf.utils import idf_parametrize


@pytest.mark.generic
@idf_parametrize('target', ['supported_targets'], indirect=['target'])
def test_tb6612fng_simple_control(dut: IdfDut) -> None:
    binary_file = os.path.join(dut.app.binary_path, 'tb6612fng_simple_control.bin')
    bin_size = os.path.getsize(binary_file)
    logging.info('tb6612fng_simple_control_bin_size: %sKB', bin_size // 1024)

    dut.expect_exact('TB6612FNG example ready')
    dut.expect_exact('Command format: <channel> <direction> <speed> <duration_ms>')
    dut.expect_exact('Waiting for serial commands...')
