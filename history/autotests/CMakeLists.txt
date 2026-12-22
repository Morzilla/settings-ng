include(ECMAddTests)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
ecm_add_test(historytest.cpp LINK_LIBRARIES ng_history Qt::Test KF6::ConfigCore)
