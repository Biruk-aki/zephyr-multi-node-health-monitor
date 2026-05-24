def pytest_addoption(parser):
    parser.addoption("--port", action="store", required=True, help="Serial port of base station e.g. COM23")