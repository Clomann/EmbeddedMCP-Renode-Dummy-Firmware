*** Comments ***
Renode smoke test (SR-CI-1): boot, banner, the console and the test API. A reply follows
the previous prompt on the same line, so the keywords allow "> " before it.

    renode-test renode/smoke.robot --variable ELF:$PWD/build/zephyr/zephyr.elf --variable VERSION:0.1.0

*** Variables ***
${ELF}              ${CURDIR}/../build/zephyr/zephyr.elf
${VERSION}          0.1.0
${PLATFORM}         @${CURDIR}/dummy.repl


*** Keywords ***
Create Machine
    Execute Command    mach create "dummy"
    Execute Command    machine LoadPlatformDescription ${PLATFORM}
    Execute Command    $bin=@${ELF}
    Execute Command    macro reset "sysbus LoadELF $bin"
    Execute Command    runMacro $reset
    ${con}=    Create Terminal Tester    sysbus.usart3    timeout=10
    ${api}=    Create Terminal Tester    sysbus.usart2    timeout=5
    Set Test Variable    ${CON}    ${con}
    Set Test Variable    ${API}    ${api}

Boot
    Create Machine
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
