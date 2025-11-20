#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
# SPDX-License-Identifier: Apache-2.0

"""
Pytest configuration file for Cyber Audio Box unit tests.
"""

import pytest


def pytest_configure(config):
    """
    Register custom markers.
    """
    config.addinivalue_line(
        "markers", "esp32s3: mark test to run on ESP32-S3 target"
    )
    config.addinivalue_line(
        "markers", "esp32: mark test to run on ESP32 target"
    )
    config.addinivalue_line(
        "markers", "generic: mark test as generic hardware test"
    )
    config.addinivalue_line(
        "markers", "hardware_required: mark test as requiring specific hardware"
    )
