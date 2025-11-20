#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
# SPDX-License-Identifier: Apache-2.0
"""
Pytest script for running Cyber Audio Box BSP unit tests.
"""
import pytest
from pytest_embedded import Dut


@pytest.mark.esp32s3
@pytest.mark.generic
def test_bsp_unit_tests(dut: Dut) -> None:
    """
    Run all BSP unit tests.

    This test simply waits for the Unity test summary and checks the result.
    """
    dut.expect_unity_test_output()
