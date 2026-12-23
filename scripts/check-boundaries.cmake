# 可直接运行 cmake -P scripts/check-boundaries.cmake。只检查项目源码，忽略第三方引擎。
set(root "${CMAKE_CURRENT_LIST_DIR}/../Classes")
function(check_layer layer forbidden)
    file(GLOB_RECURSE sources "${root}/${layer}/*.h" "${root}/${layer}/*.cpp")
    foreach(source IN LISTS sources)
        file(STRINGS "${source}" includes REGEX "^[ \t]*#[ \t]*include[ \t]*[<\"]")
        foreach(line IN LISTS includes)
            if(line MATCHES "[<\"]([.]+/)*(${forbidden})")
                message(FATAL_ERROR "Forbidden dependency in ${source}: ${line}")
            endif()
        endforeach()
        if(layer MATCHES "^(scenes|ui|services)$")
            file(STRINGS "${source}" entities REGEX
                 "CardLibrary::create[ \t]*\\(|sbire::Card([^A-Za-z0-9_]|$)|(^|[^A-Za-z0-9_:])Card[ \t]*[*&>]")
            if(entities)
                message(FATAL_ERROR "Use CardLibrary::info in ${source}: ${entities}")
            endif()
        endif()
    endforeach()
endfunction()

# 规则和个人视图必须能在无图形、无网络、无 JSON 依赖的环境下构建。
set(graphics "cocos2d|cocos/|scenes/|ui/|services/")
set(transport "net/|rapidjson/|json/|winsock|ws2tcpip")
set(platform "${graphics}|${transport}|coop/")
check_layer(core "${platform}|data/|run/|play/")
check_layer(data "${platform}|run/|play/")
check_layer(run "${platform}|play/")
check_layer(play "${platform}")

# 房主协调层接收已经解码的请求。连接层通过 CoopSession 调用规则。
set(entities "core/(Actor|Card|Deck|Effect|BattleEngine|BattleState|Relic|Enemy)\\.h|run/GameSession\\.h")
check_layer(coop "${graphics}|${transport}")
check_layer(net "${graphics}|${entities}")

# 大厅可以装配连接，控件与资源服务不认识联机对象或战斗实体。
set(presentation "${entities}|coop/CoopSession\\.h")
check_layer(scenes "${presentation}")
check_layer(ui "${entities}|scenes/|net/|coop/")
check_layer(services "${entities}|scenes/|ui/|net/|coop/")
