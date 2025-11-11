#ifndef HTTPMANAGER_H
#define HTTPMANAGER_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QUrl>
#include <QTimer>
#include <QDebug>
#include <functional>
#include <memory>

// 拦截器基类
class Interceptor : public QObject
{
    Q_OBJECT
public:
    explicit Interceptor(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~Interceptor() = default;

    // 请求拦截器 - 在请求发送前调用
    virtual void processRequest(QNetworkRequest &request, QJsonObject &data) {
        Q_UNUSED(request)
        Q_UNUSED(data)
    }

    // 响应拦截器 - 在响应返回后调用
    virtual void processResponse(QNetworkReply *reply, QJsonDocument &response) {
        Q_UNUSED(reply)
        Q_UNUSED(response)
    }

    // 错误拦截器 - 在发生错误时调用
    virtual void processError(QNetworkReply *reply, QNetworkReply::NetworkError error) {
        Q_UNUSED(reply)
        Q_UNUSED(error)
    }
};

// Token 拦截器示例
class TokenInterceptor : public Interceptor
{
    Q_OBJECT
public:
    explicit TokenInterceptor(QObject *parent = nullptr) : Interceptor(parent) {}

    void processRequest(QNetworkRequest &request, QJsonObject &data) override {
        // 从本地获取 token
        QString token = getStoredToken();
        if (!token.isEmpty()) {
            request.setRawHeader("Authorization", QString("Bearer %1").arg(token).toUtf8());
            qDebug() << "TokenInterceptor: Added Authorization header";
        }
    }

private:
    QString getStoredToken() {
        // 这里应该从 QSettings 或其他存储中获取 token
        return m_token;
    }

public:
    void setToken(const QString &token) { m_token = token; }

private:
    QString m_token;
};

// 日志拦截器示例
class LoggingInterceptor : public Interceptor
{
    Q_OBJECT
public:
    explicit LoggingInterceptor(QObject *parent = nullptr) : Interceptor(parent) {}

    void processRequest(QNetworkRequest &request, QJsonObject &data) override {
        qDebug() << "[HTTP REQUEST]" << request.url().toString();
        if (!data.isEmpty()) {
            qDebug() << "[REQUEST DATA]" << QJsonDocument(data).toJson(QJsonDocument::Compact);
        }
    }

    void processResponse(QNetworkReply *reply, QJsonDocument &response) override {
        qDebug() << "[HTTP RESPONSE]" << reply->url().toString()
        << "Status:" << reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (!response.isEmpty()) {
            qDebug() << "[RESPONSE DATA]" << response.toJson(QJsonDocument::Compact);
        }
    }

    void processError(QNetworkReply *reply, QNetworkReply::NetworkError error) override {
        qDebug() << "[HTTP ERROR]" << reply->url().toString()
        << "Error:" << error << reply->errorString();
    }
};

// 主 HTTP 管理类
class HttpManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString baseUrl READ baseUrl WRITE setBaseUrl NOTIFY baseUrlChanged)
    Q_PROPERTY(int timeout READ timeout WRITE setTimeout NOTIFY timeoutChanged)
    Q_PROPERTY(bool isLoading READ isLoading NOTIFY isLoadingChanged)

public:
    explicit HttpManager(QObject *parent = nullptr);
    ~HttpManager();

    // 基础配置
    QString baseUrl() const { return m_baseUrl; }
    void setBaseUrl(const QString &url);

    int timeout() const { return m_timeout; }
    void setTimeout(int ms);

    bool isLoading() const { return m_activeRequests > 0; }

    // 拦截器管理
    void addRequestInterceptor(Interceptor *interceptor);
    void addResponseInterceptor(Interceptor *interceptor);
    void removeInterceptor(Interceptor *interceptor);
    void clearInterceptors();

    // 便捷方法：设置认证 token
    Q_INVOKABLE void setAuthToken(const QString &token);
    Q_INVOKABLE void clearAuthToken();

    // HTTP 方法 - 供 QML 调用
    Q_INVOKABLE void get(const QString &endpoint,
                         const QVariantMap &params = QVariantMap());

    Q_INVOKABLE void post(const QString &endpoint,
                          const QVariantMap &data = QVariantMap());

    Q_INVOKABLE void put(const QString &endpoint,
                         const QVariantMap &data = QVariantMap());

    Q_INVOKABLE void deleteResource(const QString &endpoint);

    // 用于 QML 的登录方法（与你现有代码兼容）
    Q_INVOKABLE void login(const QString &username, const QString &password);
    Q_INVOKABLE void register_(const QString &username, const QString &password,
                               const QString &email);

    // 论坛相关的 API 方法
    Q_INVOKABLE void getChannels();
    Q_INVOKABLE void getPosts(int channelId);
    Q_INVOKABLE void getPostDetails(int postId);
    Q_INVOKABLE void createPost(const QString &title, const QString &content, int channelId);
    Q_INVOKABLE void createReply(int postId, const QString &content, int parentReplyId = -1);
    Q_INVOKABLE void getUserDetails(const QString &userId);

    // 管理员操作
    Q_INVOKABLE void lockPost(int postId, bool locked);
    Q_INVOKABLE void deletePost(int postId);
    Q_INVOKABLE void deleteReply(int replyId);

signals:
    // 属性变更信号
    void baseUrlChanged();
    void timeoutChanged();
    void isLoadingChanged();

    // 通用响应信号
    void requestSuccess(const QString &endpoint, const QJsonDocument &response);
    void requestError(const QString &endpoint, const QString &error, int statusCode);

    // 特定操作的响应信号（与你现有的 QML 代码兼容）
    void loginResponse(const QJsonObject &response, bool success, const QString &message);
    void registerResponse(const QJsonObject &response, bool success, const QString &message);
    void channelsLoaded(const QJsonArray &channels);
    void postsLoaded(const QJsonArray &posts);
    void postDetailsLoaded(const QJsonObject &post);
    void postCreated(bool success, const QString &message);
    void replyCreated(bool success, const QString &message);
    void userDetailsLoaded(const QJsonObject &user);

private slots:
    void handleResponse();
    void handleError(QNetworkReply::NetworkError error);
    void handleTimeout();

private:
    // 声明：处理特定端点的响应（签名要与 .cpp 完全一致）
    void handleSpecificResponse(const QString &endpoint,
                                const QJsonDocument &response,
                                int statusCode);

private:
    // 内部请求方法
    void sendRequest(const QString &method,
                     const QString &endpoint,
                     const QJsonObject &data = QJsonObject(),
                     const QVariantMap &params = QVariantMap());

    QUrl buildUrl(const QString &endpoint, const QVariantMap &params = QVariantMap()) const;

    // 执行拦截器
    void executeRequestInterceptors(QNetworkRequest &request, QJsonObject &data);
    void executeResponseInterceptors(QNetworkReply *reply, QJsonDocument &response);
    void executeErrorInterceptors(QNetworkReply *reply, QNetworkReply::NetworkError error);

private:
    QNetworkAccessManager *m_networkManager;
    QString m_baseUrl;
    int m_timeout;
    int m_activeRequests;

    // 拦截器列表
    QList<Interceptor*> m_requestInterceptors;
    QList<Interceptor*> m_responseInterceptors;

    // 内置拦截器
    TokenInterceptor *m_tokenInterceptor;
    LoggingInterceptor *m_loggingInterceptor;

    // 请求超时管理
    QHash<QNetworkReply*, QTimer*> m_timeoutTimers;
};

#endif // HTTPMANAGER_H
