#include "httpmanager.h"
#include <QUrlQuery>
#include <QSettings>

HttpManager::HttpManager(QObject *parent)
    : QObject(parent)
    , m_networkManager(new QNetworkAccessManager(this))
    , m_baseUrl("http://sidtian.com:3000")
    , m_timeout(30000) // 默认 30 秒超时
    , m_activeRequests(0)
{
    // 创建内置拦截器
    m_tokenInterceptor = new TokenInterceptor(this);
    m_loggingInterceptor = new LoggingInterceptor(this);

    // 默认添加日志拦截器
    addRequestInterceptor(m_loggingInterceptor);
    addResponseInterceptor(m_loggingInterceptor);
}

HttpManager::~HttpManager()
{
    // 清理超时定时器
    for (auto timer : m_timeoutTimers.values()) {
        timer->stop();
        timer->deleteLater();
    }
}

void HttpManager::setBaseUrl(const QString &url)
{
    if (m_baseUrl != url) {
        m_baseUrl = url;
        emit baseUrlChanged();
    }
}

void HttpManager::setTimeout(int ms)
{
    if (m_timeout != ms) {
        m_timeout = ms;
        emit timeoutChanged();
    }
}

void HttpManager::addRequestInterceptor(Interceptor *interceptor)
{
    if (interceptor && !m_requestInterceptors.contains(interceptor)) {
        m_requestInterceptors.append(interceptor);
    }
}

void HttpManager::addResponseInterceptor(Interceptor *interceptor)
{
    if (interceptor && !m_responseInterceptors.contains(interceptor)) {
        m_responseInterceptors.append(interceptor);
    }
}

void HttpManager::removeInterceptor(Interceptor *interceptor)
{
    m_requestInterceptors.removeAll(interceptor);
    m_responseInterceptors.removeAll(interceptor);
}

void HttpManager::clearInterceptors()
{
    m_requestInterceptors.clear();
    m_responseInterceptors.clear();

    // 重新添加内置拦截器
    addRequestInterceptor(m_loggingInterceptor);
    addResponseInterceptor(m_loggingInterceptor);
}

void HttpManager::setAuthToken(const QString &token)
{
    m_tokenInterceptor->setToken(token);

    // 如果 token 拦截器还没有添加，添加它
    if (!m_requestInterceptors.contains(m_tokenInterceptor)) {
        addRequestInterceptor(m_tokenInterceptor);
    }

    // 可选：保存到 QSettings
    QSettings settings;
    settings.setValue("auth/token", token);
}

void HttpManager::clearAuthToken()
{
    m_tokenInterceptor->setToken("");
    removeInterceptor(m_tokenInterceptor);

    QSettings settings;
    settings.remove("auth/token");
}

QUrl HttpManager::buildUrl(const QString &endpoint, const QVariantMap &params) const
{
    QUrl url(m_baseUrl + endpoint);

    if (!params.isEmpty()) {
        QUrlQuery query;
        for (auto it = params.begin(); it != params.end(); ++it) {
            query.addQueryItem(it.key(), it.value().toString());
        }
        url.setQuery(query);
    }

    return url;
}

void HttpManager::executeRequestInterceptors(QNetworkRequest &request, QJsonObject &data)
{
    for (Interceptor *interceptor : m_requestInterceptors) {
        interceptor->processRequest(request, data);
    }
}

void HttpManager::executeResponseInterceptors(QNetworkReply *reply, QJsonDocument &response)
{
    for (Interceptor *interceptor : m_responseInterceptors) {
        interceptor->processResponse(reply, response);
    }
}

void HttpManager::executeErrorInterceptors(QNetworkReply *reply, QNetworkReply::NetworkError error)
{
    for (Interceptor *interceptor : m_responseInterceptors) {
        interceptor->processError(reply, error);
    }
}

void HttpManager::sendRequest(const QString &method,
                              const QString &endpoint,
                              const QJsonObject &data,
                              const QVariantMap &params)
{
    // 调试输出：确认请求已被调用
    qDebug() << "[HTTP] Sending request to" << endpoint
             << "with method" << method
             << "and params" << params;
    QUrl url = buildUrl(endpoint, params);
    QNetworkRequest request(url);

    // 设置默认 headers
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Accept", "application/json");

    // 复制数据以便拦截器可以修改
    QJsonObject requestData = data;

    // 执行请求拦截器
    executeRequestInterceptors(request, requestData);

    // 发送请求
    QNetworkReply *reply = nullptr;

    if (method == "GET") {
        reply = m_networkManager->get(request);
    } else if (method == "POST") {
        QJsonDocument doc(requestData);
        reply = m_networkManager->post(request, doc.toJson());
    } else if (method == "PUT") {
        QJsonDocument doc(requestData);
        reply = m_networkManager->put(request, doc.toJson());
    } else if (method == "DELETE") {
        reply = m_networkManager->deleteResource(request);
    }

    if (!reply) {
        qWarning() << "Failed to create network request for method:" << method;
        return;
    }

    // 增加活跃请求计数
    m_activeRequests++;
    emit isLoadingChanged();

    // 设置超时定时器
    QTimer *timer = new QTimer(this);
    timer->setSingleShot(true);
    timer->setInterval(m_timeout);
    connect(timer, &QTimer::timeout, [this, reply]() {
        reply->abort();
        handleTimeout();
    });
    timer->start();
    m_timeoutTimers[reply] = timer;

    // 连接响应信号
    connect(reply, &QNetworkReply::finished, this, &HttpManager::handleResponse);
    connect(reply, &QNetworkReply::errorOccurred, this, &HttpManager::handleError);

    // 保存端点信息到 reply
    reply->setProperty("endpoint", endpoint);
    reply->setProperty("method", method);
}

void HttpManager::handleResponse()
{

    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) return;

    // 停止并删除超时定时器
    if (m_timeoutTimers.contains(reply)) {
        m_timeoutTimers[reply]->stop();
        m_timeoutTimers[reply]->deleteLater();
        m_timeoutTimers.remove(reply);
    }

    // 减少活跃请求计数
    m_activeRequests--;
    emit isLoadingChanged();

    QString endpoint = reply->property("endpoint").toString();
    int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    if (reply->error() == QNetworkReply::NoError) {
        QByteArray responseData = reply->readAll();
        QJsonDocument response = QJsonDocument::fromJson(responseData);

        // 执行响应拦截器
        executeResponseInterceptors(reply, response);

        // 发送通用成功信号
        emit requestSuccess(endpoint, response);

        // 处理特定端点的响应
        handleSpecificResponse(endpoint, response, statusCode);
    }

    reply->deleteLater();
}

void HttpManager::handleError(QNetworkReply::NetworkError error)
{
    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) return;

    QString endpoint = reply->property("endpoint").toString();
    QString errorString = reply->errorString();
    int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    // 执行错误拦截器
    executeErrorInterceptors(reply, error);

    // 发送错误信号
    emit requestError(endpoint, errorString, statusCode);

    // 特定错误处理
    if (endpoint.contains("/login")) {
        emit loginResponse(QJsonObject(), false, errorString);
    } else if (endpoint.contains("/register")) {
        emit registerResponse(QJsonObject(), false, errorString);
    }
}

void HttpManager::handleTimeout()
{
    emit requestError("", "Request timeout", 0);
}

// 处理特定端点的响应
void HttpManager::handleSpecificResponse(const QString &endpoint,
                                         const QJsonDocument &response,
                                         int statusCode)
{
    QJsonObject obj = response.object();

    if (endpoint.contains("/login")) {
        bool success = obj["code"].toInt() == 1;
        QString message = obj["message"].toString();
        emit loginResponse(obj, success, message);

        // 如果登录成功，自动保存 token
        if (success && obj.contains("token")) {
            setAuthToken(obj["token"].toString());
        }
    }
    else if (endpoint.contains("/register")) {
        bool success = obj["code"].toInt() == 1;
        QString message = obj["message"].toString();
        emit registerResponse(obj, success, message);
    }
    else if (endpoint.contains("/channels")) {
        emit channelsLoaded(response.array());
    }
    else if (endpoint.contains("/posts") && !endpoint.contains("/details")) {
        emit postsLoaded(response.array());
    }
    else if (endpoint.contains("/posts/details")) {
        emit postDetailsLoaded(obj);
    }
    else if (endpoint.contains("/posts/create")) {
        bool success = obj["code"].toInt() == 1;
        QString message = obj["message"].toString();
        emit postCreated(success, message);
    }
    else if (endpoint.contains("/reply")) {
        bool success = obj["code"].toInt() == 1;
        QString message = obj["message"].toString();
        emit replyCreated(success, message);
    }
    else if (endpoint.contains("/user")) {
        emit userDetailsLoaded(obj);
    }
}

// HTTP 方法实现
void HttpManager::get(const QString &endpoint, const QVariantMap &params)
{
    sendRequest("GET", endpoint, QJsonObject(), params);
}

void HttpManager::post(const QString &endpoint, const QVariantMap &data)
{
    QJsonObject jsonData = QJsonObject::fromVariantMap(data);
    sendRequest("POST", endpoint, jsonData);
}

void HttpManager::put(const QString &endpoint, const QVariantMap &data)
{
    QJsonObject jsonData = QJsonObject::fromVariantMap(data);
    sendRequest("PUT", endpoint, jsonData);
}

void HttpManager::deleteResource(const QString &endpoint)
{
    sendRequest("DELETE", endpoint);
}

// 论坛 API 方法实现
void HttpManager::login(const QString &username, const QString &password)
{
    QJsonObject data;
    data["username"] = username;
    data["password"] = password;
    sendRequest("POST", "/login", data);
}

void HttpManager::register_(const QString &username, const QString &password, const QString &email)
{
    QJsonObject data;
    data["username"] = username;
    data["password"] = password;
    data["email"] = email;
    sendRequest("POST", "/register", data);
}

void HttpManager::getChannels()
{
    sendRequest("GET", "/channels");
}

void HttpManager::getPosts(int channelId)
{
    QVariantMap params;
    params["channelId"] = channelId;
    sendRequest("GET", "/posts", QJsonObject(), params);
}

void HttpManager::getPostDetails(int postId)
{
    sendRequest("GET", QString("/posts/details/%1").arg(postId));
}

void HttpManager::createPost(const QString &title, const QString &content, int channelId)
{
    QJsonObject data;
    data["title"] = title;
    data["content"] = content;
    data["channelId"] = channelId;
    sendRequest("POST", "/posts/create", data);
}

void HttpManager::createReply(int postId, const QString &content, int parentReplyId)
{
    QJsonObject data;
    data["postId"] = postId;
    data["content"] = content;
    if (parentReplyId >= 0) {
        data["parentReplyId"] = parentReplyId;
    }
    sendRequest("POST", "/reply", data);
}

void HttpManager::getUserDetails(const QString &userId)
{
    sendRequest("GET", QString("/user/%1").arg(userId));
}

void HttpManager::lockPost(int postId, bool locked)
{
    QJsonObject data;
    data["locked"] = locked;
    sendRequest("PUT", QString("/posts/%1/lock").arg(postId), data);
}

void HttpManager::deletePost(int postId)
{
    sendRequest("DELETE", QString("/posts/%1").arg(postId));
}

void HttpManager::deleteReply(int replyId)
{
    sendRequest("DELETE", QString("/reply/%1").arg(replyId));
}
