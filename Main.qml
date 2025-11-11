import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Controls.Material 2.15
import QtQuick.Layouts 1.15

ApplicationWindow {
    id: rootwindow
    visible: true
    width: 800
    height: 600
    maximumWidth: 2400
    minimumWidth: 600
    title: qsTr("Forum App")

    Material.theme: Material.Light
    Material.primary: "#409EFF"
    Material.accent: "#66B1FF"
    Material.background: "#F5F7FA"

    property string currentUser: ""
    property string userId: ""
    property string userRole: "visitor"
    property bool isLoggedIn: false
    property int selectedChannelId: 1
    property bool isLocked: false

    // Channel 数据模型
    ListModel {
        id: channelModel
    }

    // 帖子数据模型
    ListModel {
        id: postModel
    }

    // 连接到 httpManager 的信号
    Connections {
        target: httpManager

        // 处理频道数据加载
        function onChannelsLoaded(channels) {
            channelModel.clear()
            for (var i = 0; i < channels.length; i++) {
                channelModel.append(channels[i])
            }
            console.log("Loaded", channels.length, "channels")
        }

        // 处理帖子数据加载
        function onPostsLoaded(posts) {
            postModel.clear()
            for (var i = 0; i < posts.length; i++) {
                var post = posts[i]
                postModel.append({
                    id: post.id,
                    title: post.title,
                    content: post.content,
                    author: post.author,
                    authorId: post.authorId,
                    createdAt: post.createdAt,
                    replyCount: post.replyCount || 0,
                    locked: post.locked || false,
                    channelId: post.channelId
                })
            }
            console.log("Loaded", posts.length, "posts")
        }

        // 处理创建帖子的响应
        function onPostCreated(success, message) {
            console.log("onPostCreated fired, success:", success)
            if (success) {
                promptDialog.show(qsTr("Success"),
                                  message || qsTr("Post created successfully"), function() {
                    console.log("Refreshing posts for channel:", selectedChannelId)
                    httpManager.getPosts(selectedChannelId)  // ✅ 改为小写
                })
            } else {
                promptDialog.show(qsTr("Error"),
                                  message || qsTr("Failed to create post"), null)
            }
        }

        // 处理通用请求错误
        function onRequestError(endpoint, error, statusCode) {
            console.error("Request error:", endpoint, error, statusCode)
            if (statusCode === 401) {
                // Token 过期或无效，需要重新登录
                isLoggedIn = false
                currentUser = ""
                userId = ""
                userRole = "visitor"
                httpManager.clearAuthToken()  // ✅ 改为小写

                promptDialog.show(qsTr("Authentication Error"),
                                qsTr("Your session has expired. Please login again."),
                                function() {
                                    loginDialog.open()
                                })
            }
        }

        // 处理加载状态变化
        function onIsLoadingChanged() {
            // 可以在这里显示/隐藏全局加载指示器
            loadingOverlay.visible = httpManager.isLoading  // ✅ 改为小写
        }
    }

    // 全局加载遮罩
    Rectangle {
        id: loadingOverlay
        anchors.fill: parent
        color: "#80000000"
        visible: false
        z: 1000

        BusyIndicator {
            anchors.centerIn: parent
            running: parent.visible
            Material.accent: Material.primary
        }

        MouseArea {
            anchors.fill: parent
            // 阻止点击穿透
        }
    }

    // 提示对话框
    Dialog {
        id: promptDialog
        modal: true
        standardButtons: Dialog.Ok
        anchors.centerIn: Overlay.overlay
        width: 300
        parent: Overlay.overlay

        property string promptTitle: qsTr("Prompt")
        property string promptText: qsTr("Please take an action.")
        property var onAcceptedCallback: null

        title: promptDialog.promptTitle

        ColumnLayout {
            width: parent.width

            Label {
                text: promptDialog.promptText
                wrapMode: Text.Wrap
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
            }
        }

        onAccepted: {
            if (onAcceptedCallback) {
                onAcceptedCallback()
            }
        }

        function show(title, text, callback) {
            promptTitle = title
            promptText = text
            onAcceptedCallback = callback
            open()
        }
    }

    LoginDialog {
        id: loginDialog
        onAccepted: {
            if (isLoginMode) {
                isLoggedIn = true
            }
        }
    }

    NewPostDialog {
        id: newPostDialog
        // 使用 httpManager 创建帖子
        onAccepted: {
            if (title && content) {
                httpManager.createPost(title, content, selectedChannelId)
            }
        }
    }

    // 登录响应处理
    Connections {
        target: loginDialog
        function onLoginResponseReceived(response, isSuccess, message) {
            if (isSuccess) {
                // 更新用户信息
                currentUser = response.username || ""
                userId = response.userId || response.id || ""
                userRole = response.role || "user"
                isLoggedIn = true

                // 显示欢迎消息
                promptDialog.show(qsTr("Welcome"),
                                qsTr("Welcome back, %1!").arg(currentUser),
                                null)

                // 加载初始数据
                loadInitialData()
            }
        }

        function onRegisterResponseReceived(response, isSuccess, message, username) {
            if (isSuccess) {
                promptDialog.show(qsTr("Success"),
                                qsTr("Registration successful! Please login with your credentials."),
                                null)
            }
        }
    }

    // 主界面布局
    RowLayout {
        anchors.fill: parent
        spacing: 0

        // 侧边栏 - 频道列表
        Rectangle {
            Layout.preferredWidth: 200
            Layout.fillHeight: true
            color: "#FFFFFF"
            border.color: "#E4E7ED"
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                // 频道标题
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 50
                    color: Material.primary

                    Label {
                        anchors.centerIn: parent
                        text: qsTr("Channels")
                        color: "white"
                        font.bold: true
                        font.pixelSize: 16
                    }
                }

                // 频道列表
                ListView {
                    id: channelListView
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    model: channelModel
                    delegate: ItemDelegate {
                        width: parent.width
                        height: 48

                        background: Rectangle {
                            color: selectedChannelId === model.id ? "#ECF5FF" : "transparent"

                            Rectangle {
                                anchors.bottom: parent.bottom
                                width: parent.width
                                height: 1
                                color: "#E4E7ED"
                            }
                        }

                        Row {
                            anchors.left: parent.left
                            anchors.leftMargin: 16
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 8

                            Label {
                                text: "#"
                                color: "#909399"
                            }

                            Label {
                                text: model.name || ""
                                color: selectedChannelId === model.id ? Material.primary : "#303133"
                            }
                        }

                        onClicked: {
                            selectedChannelId = model.id
                            httpManager.getPosts(model.id)  // ✅ 改为小写
                        }
                    }
                }

                // 刷新按钮
                Button {
                    Layout.fillWidth: true
                    Layout.margins: 10
                    text: qsTr("Refresh Channels")
                    onClicked: {
                        httpManager.getChannels()  // ✅ 改为小写
                    }
                }
            }
        }

        // 主内容区域
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: "#F5F7FA"

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 20
                spacing: 10

                // 顶部工具栏
                RowLayout {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 40

                    Label {
                        text: isLoggedIn ? qsTr("Welcome, %1").arg(currentUser) : qsTr("Not logged in")
                        font.pixelSize: 14
                        color: "#606266"
                    }

                    Item { Layout.fillWidth: true }

                    Button {
                        text: qsTr("New Post")
                        visible: isLoggedIn
                        highlighted: true
                        onClicked: newPostDialog.open()
                    }

                    Button {
                        text: isLoggedIn ? qsTr("Logout") : qsTr("Login")
                        onClicked: {
                            if (isLoggedIn) {
                                // 登出
                                isLoggedIn = false
                                currentUser = ""
                                userId = ""
                                userRole = "visitor"
                                httpManager.clearAuthToken()  // ✅ 改为小写
                                postModel.clear()
                                promptDialog.show(qsTr("Logged Out"),
                                                qsTr("You have been logged out successfully."),
                                                null)
                            } else {
                                // 打开登录对话框
                                loginDialog.open()
                            }
                        }
                    }
                }

                // 帖子列表
                ListView {
                    id: postListView
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    model: postModel
                    spacing: 10
                    clip: true

                    delegate: Rectangle {
                        width: postListView.width
                        height: 100
                        color: "white"
                        radius: 4
                        border.color: model.locked ? "#F56C6C" : "#E4E7ED"
                        border.width: 1

                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                // 打开帖子详情
                                // 这里可以加载 PostDetails.qml
                                httpManager.getPostDetails(model.id)
                            }
                        }

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 8

                            RowLayout {
                                Layout.fillWidth: true

                                Label {
                                    text: model.title || ""
                                    font.bold: true
                                    font.pixelSize: 16
                                    color: "#303133"
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                }

                                Label {
                                    text: model.locked ? qsTr("[Locked]") : ""
                                    color: "#F56C6C"
                                    font.pixelSize: 12
                                    visible: model.locked
                                }
                            }

                            Label {
                                text: (model.content || "").substring(0, 100) + "..."
                                color: "#606266"
                                font.pixelSize: 14
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                wrapMode: Text.WordWrap
                                maximumLineCount: 2
                            }

                            RowLayout {
                                Layout.fillWidth: true

                                Label {
                                    text: qsTr("By %1").arg(model.author || "Unknown")
                                    color: "#909399"
                                    font.pixelSize: 12
                                }

                                Label {
                                    text: " • "
                                    color: "#909399"
                                    font.pixelSize: 12
                                }

                                Label {
                                    text: formatDate(model.createdAt)
                                    color: "#909399"
                                    font.pixelSize: 12
                                }

                                Item { Layout.fillWidth: true }

                                Label {
                                    text: qsTr("%1 replies").arg(model.replyCount || 0)
                                    color: "#909399"
                                    font.pixelSize: 12
                                }
                            }
                        }
                    }

                    // 空状态提示
                    Label {
                        anchors.centerIn: parent
                        text: qsTr("No posts in this channel")
                        color: "#909399"
                        font.pixelSize: 16
                        visible: postModel.count === 0 && !httpManager.isLoading  // ✅ 改为小写
                    }
                }
            }
        }
    }

    // 辅助函数
    function formatDate(dateString) {
        if (!dateString) return ""
        var date = new Date(dateString)
        return Qt.formatDateTime(date, "yyyy-MM-dd hh:mm")
    }

    function loadInitialData() {
        // 加载频道列表
        httpManager.getChannels()
        // 加载默认频道的帖子
        httpManager.getPosts(selectedChannelId)
    }

    function loadPosts(channelId) {
        httpManager.getPosts(channelId)  // ✅ 改为小写
    }

    // 应用启动时的初始化
    Component.onCompleted: {
        // 设置 API 地址（如果需要动态配置）
        // httpManager.setBaseUrl("http://your-api-server.com/api")

        // 检查是否有保存的 token（自动登录）
        // 这部分逻辑可以在 C++ 中实现

        console.log("Testing HTTP...")

        // 加载频道列表
        httpManager.getChannels()  // ✅ 只保留一个调用，删除重复的
    }
}
