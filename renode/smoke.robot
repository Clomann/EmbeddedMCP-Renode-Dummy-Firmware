*** Comments ***
Renode smoke test (SR-CI-1): boot through MCUboot, banner, the console, the test API and (tag
tap) REST and the update. A reply follows the previous prompt on the same line, so the keywords
allow "> " before it. The update installs the build's own signed image: the version stays, but
the image goes the whole way, from the upload to MCUboot's copy.

    renode-test renode/smoke.robot --exclude tap --variable HEX:$PWD/build/merged_nucleo_f429zi_stm32f429xx.hex
    renode/smoke-with-tap.sh --variable HEX:... --variable UPDATE:...    # with REST: needs root and a TAP device

*** Settings ***
Library             ${CURDIR}/rest_client.py

*** Variables ***
${HEX}              ${CURDIR}/../build/merged_nucleo_f429zi_stm32f429xx.hex
${UPDATE}           ${CURDIR}/../build/app/zephyr/zephyr.signed.bin
${VERSION}          0.1.0
${URL}              http://192.0.2.1


*** Keywords ***
Create Machine
    Execute Command    include @${CURDIR}/dummy.resc
    Execute Command    sysbus LoadHEX @${HEX}
    ${con}=    Create Terminal Tester    sysbus.usart3    timeout=10
    ${api}=    Create Terminal Tester    sysbus.usart2    timeout=5
    Set Test Variable    ${CON}    ${con}
    Set Test Variable    ${API}    ${api}

Boot
    [Arguments]    ${network}=${False}
    Create Machine
    IF    ${network}    Execute Command    include @${CURDIR}/tap.resc
    Start Emulation
    Wait For Line On Uart    dummy-device ready (fw ${VERSION})    testerId=${CON}

Console Should Answer
    [Arguments]    ${command}    ${reply}
    Write Line To Uart    ${command}    testerId=${CON}    waitForEcho=false
    Wait For Line On Uart    ^(> )*${reply}    testerId=${CON}    treatAsRegex=true

Test API Should Answer
    [Arguments]    ${command}    ${reply}
    Write Line To Uart    ${command}    testerId=${API}    waitForEcho=false
    Wait For Line On Uart    ^(> )*${reply}    testerId=${API}    treatAsRegex=true


*** Test Cases ***
Boots And Answers On Both UARTs
    Boot

    Console Should Answer    help    commands: help, version, status, reboot$
    Console Should Answer    version    fw=${VERSION} hw=1$
    Console Should Answer    status    state=running uptime=\\d+\\.\\d boots=1$
    Console Should Answer    nope    ERR 1 unknown command 'nope'$

    Test API Should Answer    version    fw=${VERSION} hw=1$
    Test API Should Answer    status    mode=idle uptime_s=\\d+ temp_c=21 hum_pct=40$
    Test API Should Answer    mode fast    ERR 2 invalid mode 'fast'$
    Test API Should Answer    mode measure    OK$
    # one event every 0.2 s of virtual time; slower if SysTick runs at the wrong clock
    FOR    ${i}    IN RANGE    5
        Wait For Line On Uart    EVT meas t=21 h=40    testerId=${API}    timeout=0.3
    END
    Test API Should Answer    mode idle    OK$

Reboots On Request
    Boot
    Console Should Answer    reboot    rebooting$
    Wait For Line On Uart    dummy-device ready (fw ${VERSION})    testerId=${CON}
    Test API Should Answer    status    mode=idle uptime_s=\\d+ temp_c=21 hum_pct=40$

Answers REST
    [Tags]    tap
    Boot    network=${True}
    ${reply}=    Http Request    GET    ${URL}/api/version
    Should Be Equal    ${reply}    200 {"firmware": "${VERSION}", "hw_rev": 1}
    ${reply}=    Http Request    PUT    ${URL}/api/mode    {"mode": "measure"}
    Should Be Equal    ${reply}    204
    ${reply}=    Http Request    GET    ${URL}/api/status
    Should Match Regexp    ${reply}    ^200 \\{"mode": "measure", "uptime_s": \\d+, "temp_c": 21, "hum_pct": 40\\}$
    ${reply}=    Http Request    GET    ${URL}/api/nope
    Should Be Equal    ${reply}    404 {"error": "no such resource /api/nope"}
    ${reply}=    Http Request    PUT    ${URL}/api/mode    {"mode": "idle"
    Should Be Equal    ${reply}    400 {"error": "invalid JSON"}

Updates Over REST
    [Tags]    tap
    Boot    network=${True}
    ${reply}=    Http Request    PUT    ${URL}/api/mode    {"mode": "measure"}
    ${reply}=    Http Request    GET    ${URL}/iap/prepare
    Should Be Equal    ${reply}    200 {"ok": false, "reason": "logger_running"}
    ${reply}=    Http Request    PUT    ${URL}/api/mode    {"mode": "idle"}

    # a corrupted image fails the check after the upload
    ${reply}=    Http Request    GET    ${URL}/iap/prepare
    Should Be Equal    ${reply}    200 {"ok": true, "reason": "slot_erased"}
    ${reply}=    Upload    ${URL}/iap/upload    ${UPDATE}    corrupt=${True}
    Should Be Equal    ${reply}    200 {"ok": true}
    ${reply}=    Http Request    GET    ${URL}/iap/status
    Should Match Regexp    ${reply}    "upload_state": "ready", .*"verify_state": "error", .*"error_reason": "verify"
    ${reply}=    Http Request    GET    ${URL}/iap/apply
    Should Be Equal    ${reply}    200 {"ok": false, "reason": "image_not_verified"}

    # the build's own image goes through, and MCUboot installs it
    ${reply}=    Http Request    GET    ${URL}/iap/prepare
    ${reply}=    Upload    ${URL}/iap/upload    ${UPDATE}
    ${reply}=    Http Request    GET    ${URL}/iap/status
    Should Match Regexp    ${reply}    "verify_state": "verified", "verified": true, "apply_ready": true
    ${reply}=    Http Request    GET    ${URL}/iap/apply
    Should Be Equal    ${reply}    200 {"ok": true, "reason": "reboot_requested"}
    Wait For Line On Uart    upgrade secondary slot -> primary slot    testerId=${CON}
    Wait For Line On Uart    dummy-device ready (fw ${VERSION})    testerId=${CON}    timeout=120
    ${reply}=    Http Request    GET    ${URL}/api/version
    Should Be Equal    ${reply}    200 {"firmware": "${VERSION}", "hw_rev": 1}
