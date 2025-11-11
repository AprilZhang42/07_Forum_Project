import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Controls.Material 2.15
import QtQuick.Layouts 1.15

Dialog {
    id: loginDialog
    title: isLoginMode ? qsTr("Login") : qsTr("Register")
    modal: true
    standardButtons: Dialog.NoButton
    anchors.centerIn: parent
    width: 300

    property bool isLoginMode: true
    property alias username: usernameField.text
    property alias password: passwordField.text
    property alias email: emailField.text
    property alias confirmPassword: confirmPasswordField.text

    // 登录响应信号
    signal loginResponseReceived(variant response, bool isSuccess, string message)
    // 注册响应信号
    signal registerResponseReceived(variant response, bool isSuccess, string message, string username)

    // 连接到 HttpManager 的信号
    Connections {
        target: httpManager
        
        function onLoginResponse(response, success, message) {
            busyIndicator.visible = false
            submitButton.enabled = true
            
            if (success) {
                console.log("Login successful:", message)
                loginDialog.loginResponseReceived(response, true, message)
                successTimer.start()
            } else {
                errorLabel.text = message || qsTr("Login failed")
                loginDialog.loginResponseReceived(response, false, message)
            }
        }
        
        function onRegisterResponse(response, success, message) {
            busyIndicator.visible = false
            submitButton.enabled = true
            
            if (success) {
                console.log("Registration successful:", message)
                loginDialog.registerResponseReceived(response, true, message, usernameField.text)
                // 切换到登录模式
                isLoginMode = true
                errorLabel.text = qsTr("Registration successful! Please login.")
                errorLabel.color = Material.Green
            } else {
                errorLabel.text = message || qsTr("Registration failed")
                errorLabel.color = Material.Red
                loginDialog.registerResponseReceived(response, false, message, "")
            }
        }
    }

    Timer {
        id: successTimer
        interval: 1000
        onTriggered: {
            loginDialog.accept()
        }
    }

    ColumnLayout {
        width: parent.width
        spacing: 10

        TextField {
            id: usernameField
            placeholderText: qsTr("Username")
            Layout.fillWidth: true
            focus: true
            text: "sidtian" // 默认值，方便测试
        }

        TextField {
            id: passwordField
            placeholderText: qsTr("Password")
            Layout.fillWidth: true
            echoMode: TextInput.Password
            text: "20020606" // 默认值，方便测试
            onAccepted: {
                if (isLoginMode) {
                    handleSubmit()
                }
            }
        }

        TextField {
            id: confirmPasswordField
            placeholderText: qsTr("Confirm Password")
            Layout.fillWidth: true
            echoMode: TextInput.Password
            visible: !isLoginMode
            onAccepted: {
                if (!isLoginMode) {
                    handleSubmit()
                }
            }
        }

        TextField {
            id: emailField
            placeholderText: qsTr("Email address")
            Layout.fillWidth: true
            visible: !isLoginMode
        }

        Label {
            id: errorLabel
            text: ""
            color: Material.Red
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            visible: text !== ""
            wrapMode: Text.Wrap
        }

        BusyIndicator {
            id: busyIndicator
            Layout.alignment: Qt.AlignHCenter
            visible: false
            running: visible
        }

        Button {
            text: isLoginMode ? qsTr("Switch to Register") : qsTr("Switch to Login")
            Layout.fillWidth: true
            flat: true
            onClicked: {
                isLoginMode = !isLoginMode
                // 清空表单
                if (!isLoginMode) {
                    usernameField.text = ""
                    passwordField.text = ""
                } else {
                    usernameField.text = "sidtian"
                    passwordField.text = "20020606"
                }
                confirmPasswordField.text = ""
                emailField.text = ""
                errorLabel.text = ""
            }
        }

        Button {
            id: submitButton
            text: isLoginMode ? qsTr("Login") : qsTr("Register")
            Layout.fillWidth: true
            highlighted: true
            Material.accent: Material.primary
            onClicked: {
                handleSubmit()
            }
        }

        Button {
            text: qsTr("Cancel")
            Layout.fillWidth: true
            onClicked: {
                handleCancel()
            }
        }
    }

    // 提交处理函数
    function handleSubmit() {
        errorLabel.text = ""
        errorLabel.color = Material.Red
        
        if (isLoginMode) {
            // 登录验证
            if (usernameField.text === "" || passwordField.text === "") {
                errorLabel.text = qsTr("Username and password are required")
                return
            }
            
            // 显示加载指示器
            busyIndicator.visible = true
            submitButton.enabled = false
            
            // 使用 HttpManager 发送登录请求
            httpManager.login(usernameField.text, passwordField.text)
            
        } else {
            // 注册验证
            if (usernameField.text === "" || passwordField.text === "" || 
                confirmPasswordField.text === "" || emailField.text === "") {
                errorLabel.text = qsTr("All fields are required")
                return
            }
            
            if (passwordField.text !== confirmPasswordField.text) {
                errorLabel.text = qsTr("Passwords do not match")
                return
            }
            
            if (!validateEmail(emailField.text)) {
                errorLabel.text = qsTr("Invalid email address")
                return
            }
            
            // 显示加载指示器
            busyIndicator.visible = true
            submitButton.enabled = false
            
            // 使用 HttpManager 发送注册请求
            httpManager.register_(usernameField.text, passwordField.text, emailField.text)
        }
    }

    // 取消处理函数
    function handleCancel() {
        // 重置表单
        usernameField.text = ""
        passwordField.text = ""
        confirmPasswordField.text = ""
        emailField.text = ""
        errorLabel.text = ""
        busyIndicator.visible = false
        submitButton.enabled = true
        
        // 关闭对话框
        loginDialog.reject()
    }

    // 邮箱验证函数
    function validateEmail(email) {
        var re = /^[^\s@]+@[^\s@]+\.[^\s@]+$/
        return re.test(email)
    }

    // 对话框打开时重置状态
    onOpened: {
        errorLabel.text = ""
        busyIndicator.visible = false
        submitButton.enabled = true
        usernameField.forceActiveFocus()
    }
}
